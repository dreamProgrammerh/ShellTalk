# ShellTalk v2 wrapper for PowerShell.
# Control channel: stderr.  Dispatch: exit code <%code%> (69).
if (-not (Test-Path Variable:_<%unique%>_guard)) {
  $_<%unique%>_guard = $true
  function <%name%> {
    # Session-level clear: remove this wrapper from the current shell session.
    if ($args.Count -gt 0 -and $args[0] -eq "<%end-flag%>") {
      Remove-Item Function:<%name%> -ErrorAction SilentlyContinue
      Remove-Item Variable:\_<%unique%>_guard -ErrorAction SilentlyContinue
      Write-Host <%end-msg%>
      $global:LASTEXITCODE = 0
      return
    }

    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = "<%program%>"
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

    # Not a ShellTalk protocol response: pass through stderr and exit code
    if ($code -ne <%code%>) {
      if ($stderr) {
        [Console]::Error.WriteLine($stderr)
      }
      $global:LASTEXITCODE = $code
      return
    }

    # Empty stderr: nothing to process
    if (-not $stderr) {
      $global:LASTEXITCODE = 0
      return
    }

    # ---- v2 protocol: unified code, opcode-prefixed lines ----
    $lines = $stderr -split "`r`n" | ForEach-Object { $_.Trim() }
    foreach ($line in $lines) {
      if ($line -eq '') { continue }
      if ($line.Length -lt 3) { continue }
      if ($line[2] -ne '|') { continue }

      $op = $line.Substring(0, 2)
      $payload = $line.Substring(3)

      # 0x opcodes: no payload needed
      switch ($op) {
        '00' { continue } # ping: no-op

        '01' { # self-uninstall
          Remove-Item Function:<%name%> -ErrorAction SilentlyContinue
          Remove-Item Variable:\_<%unique%>_guard -ErrorAction SilentlyContinue
          Write-Host <%end-msg%>
          $global:LASTEXITCODE = 0
          return
        }

        '02' { # self-update: reload init script
          Remove-Item Variable:\_<%unique%>_guard -ErrorAction SilentlyContinue
          & <%name%> <%start-flag%>pwsh
          $global:LASTEXITCODE = 0
          return
        }
      }

      # Empty payload: 1x/2x/3x opcodes need one
      if (-not $payload) { continue }

      # 1x/2x/3x opcodes: payload required
      switch ($op) {
        '10' { # set env var: "10|KEY=VALUE"
          if ($payload -match '=') {
            $kv = $payload -split '=', 2
            Set-Item -Path "Env:$($kv[0])" -Value $kv[1]
            Set-Variable -Name $kv[0] -Value $kv[1] -Scope Global
          }
        }

        '11' { # unset env var: "11|KEY"
          Remove-Item Env:$payload -ErrorAction SilentlyContinue
          Remove-Item Variable:$payload -ErrorAction SilentlyContinue
        }

        '12' { # append to PATH: "12|/path"
          $env:PATH += ";" + $payload
          Set-Variable -Name PATH -Value $env:PATH -Scope Global
        }

        '13' { # prepend to PATH: "13|/path"
          $env:PATH = $payload + ";" + $env:PATH
          Set-Variable -Name PATH -Value $env:PATH -Scope Global
        }

        '14' { # write var to file: "14|KEY:/path/to/file"
          $kv = $payload -split ':', 2
          if ($kv[0] -and $kv[1]) {
            $val = Get-Item Env:$kv[0] -ErrorAction SilentlyContinue
            if ($val) { Set-Content -Path $kv[1] -Value $val.Value -NoNewline }
            Add-Content -Path $kv[1] -Value "`n" -NoNewline
          }
        }

        '15' { # reload env from file: "15|/path/to/file"
          Invoke-Expression (Get-Content -Raw $payload)
        }

        '20' { # raw command: "20|command"
          Invoke-Expression $payload
        }

        '21' { # cross-shell cd: "21|/dir"
          Set-Location $payload
        }

        '22' { # mkdir: "22|path"
          New-Item -ItemType Directory -Path $payload -Force
        }

        '23' { # rmdir: "23|path"
          Remove-Item -Path $payload -Recurse -Force
        }

        '24' { # create file: "24|path"
          New-Item -ItemType File -Path $payload -Force
        }

        '25' { # remove file: "25|path"
          Remove-Item -Path $payload -Force
        }

        '26' { # copy: "26|src dest"
          $parts = $payload -split ' ', 2
          Copy-Item -Path $parts[0] -Destination $parts[1] -Force
        }

        '27' { # move/rename: "27|old new"
          $parts = $payload -split ' ', 2
          Move-Item -Path $parts[0] -Destination $parts[1] -Force
        }

        '30' { # raw error to stderr: "30|message"
          [Console]::Error.WriteLine($payload)
        }

        '31' { # formatted error: "31|title:message:code"
          $kv = $payload -split ':', 3
          $msg = "{0}: {1} (code {2})" -f $kv[0], $kv[1], $kv[2]
          [Console]::Error.WriteLine($msg)
        }

        '32' { # warning: "32|message"
          [Console]::Error.WriteLine("warning: $payload")
        }

        '33' { # info: "33|message"
          [Console]::Error.WriteLine("info: $payload")
        }

        '34' { # success: "34|message"
          [Console]::Error.WriteLine("success: $payload")
        }
      }
    }
    $global:LASTEXITCODE = 0
  }
}
