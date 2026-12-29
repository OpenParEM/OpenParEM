if ($args.Count -ne 3 -or "$($args[1])" -notmatch '^\d+$' -or "$($args[2])" -notmatch '^\d+$') {
    Write-Host "Usage: change_slot_count.ps1 directory from to"
    Write-Host "       where directory is the starting directory for making changes"
    Write-Host "             from is an integer existing slot count number"
    Write-Host "             to is an integer changed slot count number"
    Write-Host ""
    Write-Host "Recursively changes the slot count number to adjust projects for smaller or larger machines."
    exit 1
}

$root, $from, $to = $args
$pattern = "gui\.slot\.count $from(?!\d)"
$newText = "gui.slot.count $to"
$encoding = [System.Text.Encoding]::GetEncoding(28591)   # keeps every byte as it was

Get-ChildItem -LiteralPath $root -Recurse -File |
    Where-Object { $_.Extension -ceq '.proj' } |
    ForEach-Object {
        $text = [System.IO.File]::ReadAllText($_.FullName, $encoding)
        if ($text -cmatch $pattern) {
            Write-Host "Modifying: $($_.FullName)"
            [System.IO.File]::WriteAllText($_.FullName, ($text -creplace $pattern, $newText), $encoding)
        }
    }