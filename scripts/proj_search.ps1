function Show-Usage($code) {
    Write-Host "Usage: proj_search has|hasnot search_term"
    exit $code
}

if ($args.Count -eq 1 -and $args[0] -cin '-h', '--help') { Show-Usage 0 }
if ($args.Count -ne 2) { Show-Usage 1 }

$operation, $searchTerm = $args
if ($operation -cnotin 'has', 'hasnot') { Show-Usage 1 }

Get-ChildItem -Recurse -File |
    Where-Object { $_.Extension -eq '.proj' } |
    ForEach-Object {
        $path = Resolve-Path -LiteralPath $_.FullName -Relative
        $found = Select-String -LiteralPath $_.FullName -Pattern $searchTerm -CaseSensitive

        if ($operation -ceq 'has') {
            $found | ForEach-Object { "${path}:$($_.Line)" }
        }
        elseif (-not $found) {
            $path
        }
    }