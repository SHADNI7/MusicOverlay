param([string]$Filter='', [string]$Pin='', [string]$Preferred='', [ValidateSet('stable','windows','vlc','browser')][string]$Priority='stable', [switch]$AllowFallback, [switch]$InventoryOnly, [switch]$Probe)
$ErrorActionPreference='Stop'; [Console]::OutputEncoding=[Text.UTF8Encoding]::new($false)
Add-Type -AssemblyName System.Runtime.WindowsRuntime
$asTask=[System.WindowsRuntimeSystemExtensions].GetMethods()|Where-Object {$_.Name -eq 'AsTask' -and $_.IsGenericMethod -and $_.GetParameters().Length -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1'}|Select-Object -First 1
function Await-Result($op,[type]$t){$task=$asTask.MakeGenericMethod($t).Invoke($null,@($op));if(!$task.Wait(2000)){throw 'timeout'};$task.Result}
try {
 $mgrType=[Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager,Windows.Media.Control,ContentType=WindowsRuntime];$mediaType=[Windows.Media.Control.GlobalSystemMediaTransportControlsSessionMediaProperties,Windows.Media.Control,ContentType=WindowsRuntime]
 $mgr=Await-Result ($mgrType::RequestAsync()) $mgrType
 if($Probe){@{available=($null -ne $mgr);api='GSMTC'}|ConvertTo-Json -Compress;exit}
 function Source-Key([string]$id){$h=[Security.Cryptography.SHA256]::Create();try{'gsm:'+([BitConverter]::ToString($h.ComputeHash([Text.Encoding]::UTF8.GetBytes($id.ToLowerInvariant()))).Replace('-','').ToLowerInvariant())}finally{$h.Dispose()}}
 function Is-Browser([string]$id){$id -match '(?i)chrome|msedge|firefox|opera|vivaldi|brave|browser|yandex|waterfox'}
 function Pass-Filter([string]$id){$Filter -in '', 'all' -or ($Filter -eq 'browser' -and (Is-Browser $id)) -or ($Filter -eq 'yandex' -and $id -match '(?i)yandex') -or ($Filter -eq 'vlc' -and $id -match '(?i)vlc|videolan') -or ($Filter -notin 'browser','yandex','vlc','all','' -and $id -match [regex]::Escape($Filter))}
 $sessions=@($mgr.GetSessions()|Where-Object {$_.SourceAppUserModelId -and $_.SourceAppUserModelId -notmatch '(?i)private|incognito|inprivate|^obs64(\.exe)?$|^obs-studio$'})
 # Only identities, counts and playback status for nonselected sessions.
 # No title, artist, artwork or browsing content collected from inventory.
 $rows=@(foreach($candidate in $sessions){try{$raw=[string]$candidate.SourceAppUserModelId;$st=[string]$candidate.GetPlaybackInfo().PlaybackStatus;[pscustomobject]@{session=$candidate;key=(Source-Key $raw);app=$raw;state=$st;browser=(Is-Browser $raw)}}catch{}})
 $inventory=@($rows|Group-Object key|Select-Object -First 100|ForEach-Object {$group=$_.Group;@{key=$_.Name;app=$group[0].app;count=$_.Count;playing=(@($group|Where-Object state -eq 'Playing').Count -gt 0);paused=(@($group|Where-Object state -eq 'Paused').Count -gt 0);browser=$group[0].browser}})
 $pinState='none';$selected=$null;$m=$null
 if($Pin -match '^gsm:[a-f0-9]{64}$'){
  $pinRows=@($rows|Where-Object key -eq $Pin)
  if($pinRows.Count -gt 1){$pinState='ambiguous'}elseif($pinRows.Count -eq 1){$pinState='unavailable';if($pinRows[0].state -in 'Playing','Paused'){try{$props=Await-Result ($pinRows[0].session.TryGetMediaPropertiesAsync()) $mediaType;if(![string]::IsNullOrWhiteSpace($props.Title)){$selected=$pinRows[0];$m=$props;$pinState='available'}}catch{}}}else{$pinState='unavailable'}
 }
 if(!$selected -and !$InventoryOnly -and ($Pin -eq '' -or $AllowFallback)){
  $preferred=$mgr.GetCurrentSession();$currentKey=if($preferred){Source-Key ([string]$preferred.SourceAppUserModelId)}else{''}
  $ordered=@($rows|Where-Object { (Pass-Filter $_.app) -and ($Pin -eq '' -or $_.key -ne $Pin) }|Sort-Object @{Expression={if($Priority -eq 'browser' -and $_.browser){0}elseif($Priority -eq 'browser'){1}else{0}}},@{Expression={if($Priority -eq 'stable' -and $_.key -eq $Preferred){0}elseif($_.key -eq $currentKey){1}else{2}}})
  foreach($want in 'Playing','Paused'){foreach($row in $ordered){try{if($row.state -ne $want){continue};$props=Await-Result ($row.session.TryGetMediaPropertiesAsync()) $mediaType;if([string]::IsNullOrWhiteSpace($props.Title)){continue};$selected=$row;$m=$props;break}catch{}};if($selected){break}}
 }
 if(!$selected){@{available=$true;inventory=$inventory;selected=$null;pinState=$pinState}|ConvertTo-Json -Compress -Depth 5;exit}
 $s=$selected.session
 $timeline=$s.GetTimelineProperties();$playback=$s.GetPlaybackInfo();$timelineState=[string]$playback.PlaybackStatus;$playing=$timelineState -eq 'Playing';$sampledAt=[DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds();$updatedAt=$timeline.LastUpdatedTime.ToUnixTimeMilliseconds();$rate=if($null -ne $playback.PlaybackRate){[double]$playback.PlaybackRate}else{$null};$start=$timeline.StartTime.TotalSeconds;$art=''
 try {if($m.Thumbnail){$stType=[Windows.Storage.Streams.IRandomAccessStreamWithContentType,Windows.Storage.Streams,ContentType=WindowsRuntime];$st=Await-Result ($m.Thumbnail.OpenReadAsync()) $stType;$inputStream=([System.IO.WindowsRuntimeStreamExtensions].GetMethods()|Where-Object {$_.Name -eq 'AsStream' -and $_.GetParameters().Length -eq 1}|Select-Object -First 1).Invoke($null,@($st));try{if($inputStream.Length -gt 3 -and $inputStream.Length -le 1048576){$ms=[IO.MemoryStream]::new();$inputStream.CopyTo($ms);$bytes=$ms.ToArray();$mime=if($bytes[0] -eq 137 -and $bytes[1] -eq 80){'image/png'}elseif($bytes[0] -eq 255 -and $bytes[1] -eq 216){'image/jpeg'}elseif($bytes[0] -eq 82 -and $bytes[1] -eq 73 -and $bytes[8] -eq 87){'image/webp'}else{''};if($mime){$art="data:$mime;base64,"+[Convert]::ToBase64String($bytes)}}}finally{$inputStream.Dispose()}}}catch{}
 $track=@{provider='local';title=[string]$m.Title;artist=[string]$m.Artist;app=[string]$s.SourceAppUserModelId;sourceKey=$selected.key;playing=$playing;position=[Math]::Max(0,$timeline.Position.TotalSeconds-$start);duration=[Math]::Max(0,$timeline.EndTime.TotalSeconds-$start);artworkUrl=$art;timelineUpdatedAtMs=$updatedAt;timelineSampledAtMs=$sampledAt;timelineRate=$rate;timelineState=$timelineState}
 @{available=$true;inventory=$inventory;selected=$track;pinState=$pinState}|ConvertTo-Json -Compress -Depth 5
}catch{if($Probe){'{"available":false,"api":"GSMTC"}'}else{'{"available":false}'}}
