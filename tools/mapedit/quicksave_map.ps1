# The profile's QuickSave record (save_format.cpp): F8 opens its map, and a save of another map loaded there crashes the
# game. Sets the record's map (run_saves.ps1 before a run, run_game_test.ps1 before each chained load)
function Set-QuickSaveMap([int]$id, [string]$userProfile)
{
    $b = [IO.File]::ReadAllBytes($userProfile)
    # The record: its name as an FString (length 10, "QuickSave", 0), then the map's low byte, the difficulty, the
    # map's high two bytes
    $key = [byte[]](@(10) + [Text.Encoding]::ASCII.GetBytes("QuickSave") + @(0))
    $found = @()
    for ($i = 0; $i -le $b.Length - $key.Length - 4; ++$i) {
        $match = $true
        for ($k = 0; $k -lt $key.Length; ++$k) { if ($b[$i + $k] -ne $key[$k]) { $match = $false; break } }
        if ($match) { $found += $i }
    }
    if ($found.Count -ne 1) { throw "the profile has $($found.Count) QuickSave records, not one" }
    $at = $found[0] + $key.Length
    $b[$at] = [byte]($id -band 0xFF)
    $b[$at + 2] = [byte](($id -shr 8) -band 0xFF)
    $b[$at + 3] = [byte](($id -shr 16) -band 0xFF)
    [IO.File]::WriteAllBytes($userProfile, $b)
}
