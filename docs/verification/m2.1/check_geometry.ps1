param(
    [Parameter(Mandatory = $true)]
    [string] $ResultsFile,

    [Parameter(Mandatory = $true)]
    [string] $CaseId,

    [string] $CasesFile
)

$ErrorActionPreference = "Stop"
if ([string]::IsNullOrWhiteSpace($CasesFile)) {
    $CasesFile = Join-Path $PSScriptRoot "geometry_cases.json"
}

function Stop-WithError([string] $Message) {
    [Console]::Error.WriteLine("ERROR: $Message")
    exit 2
}

function Get-Number($Value, [string] $Description) {
    $number = 0.0
    if (-not [double]::TryParse(
            [string] $Value,
            [System.Globalization.NumberStyles]::Float,
            [System.Globalization.CultureInfo]::InvariantCulture,
            [ref] $number
        ) -or [double]::IsNaN($number) -or [double]::IsInfinity($number)) {
        throw "$Description must be a finite number."
    }
    return $number
}

function Read-JsonFile([string] $Path) {
    $resolved = (Resolve-Path -LiteralPath $Path -ErrorAction Stop).Path
    return Get-Content -LiteralPath $resolved -Raw | ConvertFrom-Json -ErrorAction Stop
}

function Get-Distance($Point, $Circle) {
    $dx = $Point.X - $Circle.X
    $dy = $Point.Y - $Circle.Y
    return [Math]::Sqrt(($dx * $dx) + ($dy * $dy))
}

function Test-InsideBoth($Point, $First, $Second, [double] $Epsilon) {
    return ((Get-Distance $Point $First) -le ($First.Radius + $Epsilon)) -and
        ((Get-Distance $Point $Second) -le ($Second.Radius + $Epsilon))
}

function Get-Relationship($First, $Second, [double] $Epsilon) {
    $dx = $First.X - $Second.X
    $dy = $First.Y - $Second.Y
    $distance = [Math]::Sqrt(($dx * $dx) + ($dy * $dy))
    $sum = $First.Radius + $Second.Radius
    $difference = [Math]::Abs($First.Radius - $Second.Radius)
    if ($distance -le $Epsilon -and $difference -le $Epsilon) {
        return @{ Name = "coincident"; Distance = $distance }
    }
    if ([Math]::Abs($distance - $sum) -le $Epsilon) {
        return @{ Name = "external_tangent"; Distance = $distance }
    }
    if ([Math]::Abs($distance - $difference) -le $Epsilon) {
        return @{ Name = "internal_tangent"; Distance = $distance }
    }
    if ($distance -gt ($sum + $Epsilon)) {
        return @{ Name = "disjoint"; Distance = $distance }
    }
    if ($distance -lt ($difference - $Epsilon)) {
        return @{ Name = "containment"; Distance = $distance }
    }
    return @{ Name = "partial_overlap"; Distance = $distance }
}

function Add-Segment($Segments, $Start, $End) {
    [void] $Segments.Add(@{ Start = $Start; End = $End })
}

function Test-CrossingStrokes($Segments, $First, $Second, [double] $Epsilon) {
    for ($i = 0; $i -lt $Segments.Count; $i++) {
        $a = $Segments[$i].Start
        $b = $Segments[$i].End
        $rx = $b.X - $a.X
        $ry = $b.Y - $a.Y
        $lengthA = [Math]::Sqrt(($rx * $rx) + ($ry * $ry))
        if ($lengthA -le $Epsilon -or -not (Test-InsideBoth $a $First $Second $Epsilon) -or -not (Test-InsideBoth $b $First $Second $Epsilon)) {
            continue
        }
        for ($j = $i + 1; $j -lt $Segments.Count; $j++) {
            $c = $Segments[$j].Start
            $d = $Segments[$j].End
            $sx = $d.X - $c.X
            $sy = $d.Y - $c.Y
            $lengthB = [Math]::Sqrt(($sx * $sx) + ($sy * $sy))
            if ($lengthB -le $Epsilon -or -not (Test-InsideBoth $c $First $Second $Epsilon) -or -not (Test-InsideBoth $d $First $Second $Epsilon)) {
                continue
            }
            $denominator = ($rx * $sy) - ($ry * $sx)
            if ([Math]::Abs($denominator) -le $Epsilon) {
                continue
            }
            $qpx = $c.X - $a.X
            $qpy = $c.Y - $a.Y
            $t = (($qpx * $sy) - ($qpy * $sx)) / $denominator
            $u = (($qpx * $ry) - ($qpy * $rx)) / $denominator
            if ($t -le 0 -or $t -ge 1 -or $u -le 0 -or $u -ge 1) {
                continue
            }
            $crossing = @{ X = $a.X + ($t * $rx); Y = $a.Y + ($t * $ry) }
            if (Test-InsideBoth $crossing $First $Second $Epsilon) {
                return $true
            }
        }
    }
    return $false
}

try {
    $expectations = Read-JsonFile $CasesFile
    $expectedMatches = @($expectations.cases | Where-Object { $_.id -ceq $CaseId })
    if ($expectedMatches.Count -ne 1) {
        Stop-WithError "Expected exactly one case '$CaseId' in '$CasesFile'; found $($expectedMatches.Count)."
    }
    $expectedCase = $expectedMatches[0]
    $results = Read-JsonFile $ResultsFile
} catch {
    Stop-WithError $_.Exception.Message
}

$collectionName = if ($expectedCase.collection) { [string] $expectedCase.collection } else { "cases" }
$resultCollection = $results.$collectionName
if ($null -eq $resultCollection) {
    Stop-WithError "Results file has no '$collectionName' collection."
}
$resultId = if ($expectedCase.resultId) { [string] $expectedCase.resultId } else { $CaseId }
$resultMatches = @($resultCollection | Where-Object { $_.id -ceq $resultId })
if ($expectedCase.resultIndex) {
    $resultIndex = [int] $expectedCase.resultIndex
    if ($resultIndex -lt 1 -or $resultIndex -gt $resultMatches.Count) {
        Stop-WithError "Result index $resultIndex is not present for '$resultId' in '$collectionName'."
    }
    $resultCase = $resultMatches[$resultIndex - 1]
} elseif ($resultMatches.Count -ne 1) {
    Stop-WithError "Expected exactly one result '$resultId' in '$collectionName'; found $($resultMatches.Count)."
} else {
    $resultCase = $resultMatches[0]
}
$steps = @($resultCase.steps)
if ($expectedCase.attemptIndex) {
    $attemptIndex = [int] $expectedCase.attemptIndex
    if ($attemptIndex -lt 1 -or $attemptIndex -gt @($resultCase.attempts).Count) {
        Stop-WithError "Attempt index $attemptIndex is not present for result '$resultId'."
    }
    $steps = @($resultCase.attempts[$attemptIndex - 1].steps)
}

$failures = [System.Collections.Generic.List[string]]::new()
$validSteps = [System.Collections.Generic.List[object]]::new()
$stepNumber = 0
foreach ($step in $steps) {
    $stepNumber++
    $circles = [System.Collections.Generic.List[object]]::new()
    $markers = [System.Collections.Generic.List[object]]::new()
    $segments = [System.Collections.Generic.List[object]]::new()

    foreach ($command in $step.draw) {
        if ($null -eq $command -or $command.Count -eq 0) {
            continue
        }
        switch ([string] $command[0]) {
            "circle" {
                if ($command.Count -lt 4) {
                    [void] $failures.Add("Step ${stepNumber}: circle command has fewer than four values.")
                    continue
                }
                try {
                    $x = Get-Number $command[1] "Circle x"
                    $y = Get-Number $command[2] "Circle y"
                    $radius = Get-Number $command[3] "Circle radius"
                    if ($radius -le 0) {
                        throw "Circle radius must be positive."
                    }
                    [void] $circles.Add(@{ X = $x; Y = $y; Radius = $radius })
                } catch {
                    [void] $failures.Add("Step ${stepNumber}: $($_.Exception.Message)")
                }
            }
            "text" {
                if ($command.Count -ge 4 -and $command[3] -is [string]) {
                    try {
                        [void] $markers.Add(@{
                            X = (Get-Number $command[1] "Text x")
                            Y = (Get-Number $command[2] "Text y")
                            Label = [string] $command[3]
                        })
                    } catch {
                        [void] $failures.Add("Step ${stepNumber}: $($_.Exception.Message)")
                    }
                }
            }
            "line" {
                if ($command.Count -ge 5) {
                    try {
                        Add-Segment $segments `
                            @{ X = (Get-Number $command[1] "Line x1"); Y = (Get-Number $command[2] "Line y1") } `
                            @{ X = (Get-Number $command[3] "Line x2"); Y = (Get-Number $command[4] "Line y2") }
                    } catch {
                        [void] $failures.Add("Step ${stepNumber}: $($_.Exception.Message)")
                    }
                }
            }
            "path" {
                if ($command.Count -ge 2) {
                    $points = [System.Collections.Generic.List[object]]::new()
                    foreach ($rawPoint in $command[1]) {
                        if ($rawPoint.Count -lt 2) {
                            continue
                        }
                        try {
                            [void] $points.Add(@{
                                X = (Get-Number $rawPoint[0] "Path x")
                                Y = (Get-Number $rawPoint[1] "Path y")
                            })
                        } catch {
                            [void] $failures.Add("Step ${stepNumber}: $($_.Exception.Message)")
                        }
                    }
                    for ($pointIndex = 1; $pointIndex -lt $points.Count; $pointIndex++) {
                        Add-Segment $segments $points[$pointIndex - 1] $points[$pointIndex]
                    }
                }
            }
        }
    }

    $decorativeCircles = @()
    $primaryCircles = @($circles)
    if ($expectedCase.contactPointMarkerMaxRadius) {
        $limit = [double] $expectedCase.contactPointMarkerMaxRadius
        $decorativeCircles = @($circles | Where-Object { $_.Radius -le $limit })
        $primaryCircles = @($circles | Where-Object { $_.Radius -gt $limit })
    }
    if ($primaryCircles.Count -eq 2) {
        [void] $validSteps.Add(@{
            Number = $stepNumber
            First = $primaryCircles[0]
            Second = $primaryCircles[1]
            Markers = $markers
            Segments = $segments
            DecorativeCircles = $decorativeCircles
        })
    }
}

if ($validSteps.Count -ne 1) {
    [void] $failures.Add("Expected exactly one step containing both circles; found $($validSteps.Count). Circles on separate steps are not combined.")
}

$actualRelationship = "unavailable"
if ($validSteps.Count -eq 1) {
    $geometry = $validSteps[0]
    $first = $geometry.First
    $second = $geometry.Second
    $epsilon = 1e-9 * [Math]::Max(1.0, [Math]::Max(
        [Math]::Sqrt([Math]::Pow($first.X - $second.X, 2) + [Math]::Pow($first.Y - $second.Y, 2)),
        $first.Radius + $second.Radius
    ))
    $relationshipInfo = Get-Relationship $first $second $epsilon
    $actualRelationship = $relationshipInfo.Name
    if ($actualRelationship -ne [string] $expectedCase.relationship) {
        [void] $failures.Add("Expected relationship $($expectedCase.relationship); actual $actualRelationship (center distance $($relationshipInfo.Distance), radii $($first.Radius) and $($second.Radius)).")
    }
    if ($expectedCase.requireUnequalRadii -and [Math]::Abs($first.Radius - $second.Radius) -le $epsilon) {
        [void] $failures.Add("Expected unequal radii; actual radii are both $($first.Radius).")
    }

    if ($expectedCase.contactPointMarkerMaxRadius) {
        $expectedContact = @{
            X = $first.X + (($second.X - $first.X) * ($first.Radius / ($first.Radius + $second.Radius)))
            Y = $first.Y + (($second.Y - $first.Y) * ($first.Radius / ($first.Radius + $second.Radius)))
        }
        $contactLimit = [double] $expectedCase.contactPointMarkerMaxRadius
        $contactTolerance = if ($expectedCase.contactPointTolerance) { [double] $expectedCase.contactPointTolerance } else { 1.0 }
        if ($geometry.DecorativeCircles.Count -ne 1) {
            [void] $failures.Add("Expected one contact-point circle (radius <= $contactLimit); found $($geometry.DecorativeCircles.Count).")
        } elseif ((Get-Distance $geometry.DecorativeCircles[0] $expectedContact) -gt $contactTolerance) {
            [void] $failures.Add("Contact-point circle is not at the expected point ($($expectedContact.X), $($expectedContact.Y)).")
        }
    }

    $markerShape = [string] $expectedCase.markerShape
    if ($markerShape -eq "text_x") {
        $matchingMarkers = @($geometry.Markers | Where-Object { $_.Label -ceq "X" })
        if ($matchingMarkers.Count -ne 1) {
            [void] $failures.Add("Expected one text X marker in the same step as both circles; found $($matchingMarkers.Count).")
        } else {
            $marker = $matchingMarkers[0]
            $width = [double] $expectedCase.markerWidth
            $height = [double] $expectedCase.markerHeight
            $corners = @(
                @{ X = $marker.X; Y = $marker.Y },
                @{ X = $marker.X + $width; Y = $marker.Y },
                @{ X = $marker.X; Y = $marker.Y + $height },
                @{ X = $marker.X + $width; Y = $marker.Y + $height }
            )
            $outsideFirst = @($corners | Where-Object { (Get-Distance $_ $first) -gt ($first.Radius + $epsilon) }).Count
            $outsideSecond = @($corners | Where-Object { (Get-Distance $_ $second) -gt ($second.Radius + $epsilon) }).Count
            if ($outsideFirst -gt 0 -or $outsideSecond -gt 0) {
                [void] $failures.Add("Text X bounding box (${width}x${height}) is not fully inside both circles (outside corners: first=$outsideFirst, second=$outsideSecond).")
            }
        }
    } elseif ($markerShape -eq "crossing_strokes") {
        if (-not (Test-CrossingStrokes $geometry.Segments $first $second $epsilon)) {
            [void] $failures.Add("Expected two crossing stroke segments with all endpoints inside both circles in the same step.")
        }
    } elseif ($markerShape -and $markerShape -ne "none") {
        [void] $failures.Add("Unsupported markerShape '$markerShape' in expected case.")
    }
}

if ($failures.Count -gt 0) {
    foreach ($failure in $failures) {
        Write-Output "FAIL [$CaseId]: $failure"
    }
    exit 1
}

$markerSummary = if ($expectedCase.markerShape -eq "text_x") {
    "; text X bounding box inside both"
} elseif ($expectedCase.markerShape -eq "crossing_strokes") {
    "; crossing strokes inside both"
} else {
    ""
}
Write-Output "PASS [$CaseId]: relationship=$actualRelationship$markerSummary"
exit 0
