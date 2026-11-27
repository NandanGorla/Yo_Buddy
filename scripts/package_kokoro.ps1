param([Parameter(Mandatory=$true)][string]$Source, [Parameter(Mandatory=$true)][string]$Destination)
$ErrorActionPreference = 'Stop'
[void][IO.Directory]::CreateDirectory($Destination)
# The pinned Sherpa model declares a table of 54 speakers. Keep the graph and
# weights intact and change its ONNX string metadata to accept one style tensor.
$model = Join-Path $Destination 'model.int8.onnx'
Copy-Item -LiteralPath (Join-Path $Source 'model.int8.onnx') -Destination $model -Force
$stream = [IO.File]::Open($model, 'Open', 'ReadWrite')
try {
    $tail = New-Object byte[] 65536
    $offset = $stream.Length - $tail.Length
    $stream.Position = $offset
    if ($stream.Read($tail, 0, $tail.Length) -ne $tail.Length) { throw 'Incomplete Kokoro model' }
    $metadata = [Text.Encoding]::ASCII.GetString($tail)
    $entry = [char]10 + [string][char]10 + 'n_speakers' + [char]18 + [char]2 + '54'
    $index = $metadata.IndexOf($entry, [StringComparison]::Ordinal)
    if ($index -lt 0 -or $index -ne $metadata.LastIndexOf($entry, [StringComparison]::Ordinal)) {
        throw 'Unexpected speaker metadata in pinned Kokoro model'
    }
    $stream.Position = $offset + $index + $entry.Length - 2
    $stream.Write([Text.Encoding]::ASCII.GetBytes('01'), 0, 2)
} finally { $stream.Dispose() }

$pack = New-Object byte[] (510 * 256 * 4)
$table = [IO.File]::OpenRead((Join-Path $Source 'voices.bin'))
try {
    $table.Position = 3 * $pack.Length  # af_heart
    if ($table.Read($pack, 0, $pack.Length) -ne $pack.Length) { throw 'Incomplete Heart voice' }
} finally { $table.Dispose() }
$heart = Join-Path $Destination 'af_heart.bin'
[IO.File]::WriteAllBytes($heart, $pack)
$sha = [Security.Cryptography.SHA256]::Create()
try { $digest = [BitConverter]::ToString($sha.ComputeHash($pack)).Replace('-', '') }
finally { $sha.Dispose() }
if ($digest -ne 'd583ccff3cdca2f7fae535cb998ac07e9fcb90f09737b9a41fa2734ec44a8f0b') {
    throw 'Bundled Heart differs from the published voice'
}
