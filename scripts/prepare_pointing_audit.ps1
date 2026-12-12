# Generate speech fixtures without recording or playing through the microphone.
$dir=Join-Path $env:TEMP 'BuddyPointingAudit'
New-Item -ItemType Directory -Force -Path $dir | Out-Null
$items=@('Where is the new chat?','Point to Obsidian','Point to clock on screen','Point to nonexistent violet lighthouse')
for($i=0;$i -lt $items.Count;$i++){
    $voice=New-Object -ComObject SAPI.SpVoice
    $stream=New-Object -ComObject SAPI.SpFileStream
    $stream.Format.Type=18  # 16 kHz, 16-bit, mono
    $stream.Open((Join-Path $dir "$i.wav"),3,$false)
    try {
        $voice.AudioOutputStream=$stream
        [void]$voice.Speak($items[$i])
    } finally { $stream.Close() }
}
New-Item -ItemType File -Path (Join-Path $dir 'after') -Force | Out-Null