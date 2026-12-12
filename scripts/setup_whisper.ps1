param([Parameter(Mandatory=$true)][string]$DataDir)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
$homeDir=[IO.Path]::GetFullPath((Join-Path $DataDir 'whisper'))
[IO.Directory]::CreateDirectory($homeDir)|Out-Null
$stage=Join-Path $homeDir ([Guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($stage)|Out-Null
function Check-Sha([string]$file,[string]$sha){
    (Test-Path -LiteralPath $file -PathType Leaf) -and ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -eq $sha)
}
try {
 $runtime=Join-Path $homeDir 'v1.8.6'
 $exe=Join-Path $runtime 'Release\whisper-server.exe'
 if(!(Test-Path -LiteralPath $exe -PathType Leaf)){
    if(Test-Path -LiteralPath $runtime){throw 'The existing Whisper runtime folder is incomplete.'}
    $archive=Join-Path $stage 'runtime.zip'
    Invoke-WebRequest -UseBasicParsing 'https://github.com/ggml-org/whisper.cpp/releases/download/v1.8.6/whisper-bin-x64.zip' -OutFile $archive -TimeoutSec 60
    if(!(Check-Sha $archive 'B07EA0B1B4115A38E1A7B07DEBF581F0B77D999925F8ACB8F39D322B0BA0A822')){throw 'The Whisper runtime checksum does not match the official release.'}
    $expanded=Join-Path $stage 'runtime'
    Expand-Archive -LiteralPath $archive -DestinationPath $expanded
    if(!(Test-Path -LiteralPath (Join-Path $expanded 'Release\whisper-server.exe') -PathType Leaf)){throw 'The verified archive did not contain Whisper Server.'}
    Move-Item -LiteralPath $expanded -Destination $runtime
 }
 $sha='60ED5BC3DD14EEA856493D334349B405782DDCAF0028D4B5DF4088345FBA2EFE'
 $model=Join-Path $homeDir 'ggml-base.bin'
 if(!(Check-Sha $model $sha)){
    if(Test-Path -LiteralPath $model){throw 'The existing Buddy Whisper model failed verification.'}
    $cached=Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'pywhispercpp\pywhispercpp\models\ggml-base.bin'
    $temp=Join-Path $stage 'model.bin'
    if(Check-Sha $cached $sha){
      Copy-Item -LiteralPath $cached -Destination $temp
    } else {
      Invoke-WebRequest -UseBasicParsing 'https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base.bin' -OutFile $temp -TimeoutSec 180
    }
    if(!(Check-Sha $temp $sha)){throw 'The Whisper model checksum did not match.'}
    Move-Item -LiteralPath $temp -Destination $model
 }
 exit 0
} catch {
 [Console]::Error.WriteLine($_.Exception.Message)
 exit 1
} finally {
 # Remove only the fresh staging folder that this process created.
 if([IO.Path]::GetDirectoryName([IO.Path]::GetFullPath($stage)) -eq $homeDir -and (Test-Path -LiteralPath $stage)){
   Remove-Item -LiteralPath $stage -Recurse -Force
 }
}
