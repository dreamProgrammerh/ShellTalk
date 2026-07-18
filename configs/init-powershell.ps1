if (-not (Test-Path Variable:_ST_guard)) {
  $_ST_guard = $true
  function _ST_name {
    if ($args.Count -gt 0 -and $args[0] -eq "_ST_clear") {
      Remove-Item Function:\_ST_name -ErrorAction SilentlyContinue
      Remove-Item Variable:\_ST_guard -ErrorAction SilentlyContinue
      Write-Host "_ST_clear_msg"
      $global:LASTEXITCODE = 0
      return
    }
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = "_ST_name"
    $psi.UseShellExecute = $false
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.CreateNoWindow = $true
    $psi.StandardOutputEncoding = [System.Text.Encoding]::UTF8
    $psi.StandardErrorEncoding = [System.Text.Encoding]::UTF8
    if ($psi.PSObject.Properties.Name -contains 'ArgumentList') {
      foreach ($arg in $args) {
        $psi.ArgumentList.Add($arg)
      }
    } else {
      $escapedArgs = $args | ForEach-Object {
        if ($_ -match '[ "&''<>|]') {
          '"' + ($_ -replace '"', '\"') + '"'
        } else {
          $_
        }
      }
      $psi.Arguments = $escapedArgs -join ' '
    }
    $process = [System.Diagnostics.Process]::Start($psi)
    $stdoutLines = [System.Collections.Generic.List[string]]::new()
    while (-not $process.StandardOutput.EndOfStream) {
      $line = $process.StandardOutput.ReadLine()
      [Console]::Out.WriteLine($line)
      $stdoutLines.Add($line)
    }
    $stderr = $process.StandardError.ReadToEnd()
    $process.WaitForExit()
    $code = $process.ExitCode
    if ($code -eq $_ST_env_code) {
      if ($stderr) {
        $lines = $stderr -split "`r`n" | ForEach-Object { $_.Trim() }
        foreach ($line in $lines) {
          if ($line -eq '') { continue }
          if ($line -match '^\s*([^=]+?)\s*=\s*(.*)$') {
            $var = $Matches[1]
            $val = $Matches[2]
            Set-Item -Path "Env:$var" -Value $val
            Set-Variable -Name $var -Value $val -Scope Global
          }
        }
      }
      $global:LASTEXITCODE = 0
    }
    elseif ($code -eq $_ST_exe_code) {
      if ($stderr) {
        $cmd = $stderr -replace '\\\r?\n', ' '
        if ($cmd) {
          Invoke-Expression $cmd
        }
      }
      $global:LASTEXITCODE = 0
    }
    else {
      if ($stderr) {
        [Console]::Error.Write($stderr)
      }
      $global:LASTEXITCODE = $code
    }
  }
}
