# ShellTalk v2 parser for PowerShell (test build - no placeholders).
# Reads newline-separated "NN|payload" lines from the SHTL env var.
# Opcodes: 00 ping, 01 uninstall, 02 reload, 10-15 env, 20-27 fs/commands, 30-34 output.
#
# Usage: $env:SHTL='21|src'; . tools/shtl-powershell.ps1
#   then pwd is in src/

$st_wire = $env:SHTL
if (-not $st_wire) { exit 0 }

$lines = $st_wire -split "`r`n" | ForEach-Object { $_.Trim() }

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
      Remove-Item Env:SHTL_GUARD -ErrorAction SilentlyContinue
      continue
    }
    '02' { continue } # self-update: reload init script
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
