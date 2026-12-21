# ShellTalk v2 wrapper for fish.
# Control channel: stderr.  Dispatch: exit code <%code%> (69).
if not set -q _<%unique%>_guard
  set -g _<%unique%>_guard 1
  function <%name%>
    # Session-level clear: remove this wrapper from the current shell session.
    if test "$argv[1]" = "<%end-flag%>"
      functions -e <%name%>
      set -e _<%unique%>_guard
      echo <%end-msg%>
      return 0
    end

    set -l _st_stderr (command "<%program%>" $argv 2>&1 >/dev/tty)
    set -l _st_code $status

    # Not a ShellTalk protocol response: pass through stderr and exit code
    if test "$_st_code" -ne <%code%>
      if test -n "$_st_stderr"
        printf '%s\n' "$_st_stderr" >&2
      end
      return $_st_code
    end

    # Empty stderr: nothing to process
    if test -z "$_st_stderr"
      return 0
    end

    # ---- v2 protocol: unified code, opcode-prefixed lines ----
    for _st_line in $_st_stderr
      if test -z "$_st_line"
        continue
      end
      if test (string length "$_st_line") -lt 3
        continue
      end
      if test (string sub -s 3 -l 1 "$_st_line") != "|"
        continue
      end

      set -l _st_op (string sub -s 1 -l 2 "$_st_line")
      set -l _st_payload (string sub -s 4 "$_st_line")

      # 0x opcodes: no payload needed
      switch "$_st_op"
        case 00 # ping: no-op
          continue
        case 01 # self-uninstall
          functions -e <%name%>
          set -e _<%unique%>_guard
          echo <%end-msg%>
          return 0

        case 02 # self-update: reload init script
          set -e _<%unique%>_guard
          eval (command <%name%> <%start-flag%>fish)
          return 0
      end

      # Empty payload: 1x/2x/3x opcodes need one
      if test -z "$_st_payload"
        continue
      end

      # 1x/2x/3x opcodes: payload required
      switch "$_st_op"
        case 10 # set env var: "10|KEY=VALUE"
          set -l _kv (string split -m 1 = "$_st_payload")
          if test (count $_kv) -ge 2
            set -gx "$_kv[1]" "$_kv[2]"
          end

        case 11 # unset env var: "11|KEY"
          set -e "$_st_payload"

        case 12 # append to PATH: "12|/path"
          set -gx PATH "$PATH:$_st_payload"

        case 13 # prepend to PATH: "13|/path"
          set -gx PATH "$_st_payload:$PATH"

        case 14 # write var to file: "14|KEY:/path/to/file"
          set -l _kv (string split -m 1 : "$_st_payload")
          set -l _st_var "$_kv[1]"
          set -l _st_file "$_kv[2]"
          if test -n "$_st_var" -a -n "$_st_file"
            eval "printf '%s\n' \$$_st_var > \"$_st_file\""
          end

        case 15 # reload env from file: "15|/path/to/file"
          if test -f "$_st_payload"
            . "$_st_payload"
          end

        case 20 # raw command: "20|command"
          eval "$_st_payload"

        case 21 # cross-shell cd: "21|/dir"
          cd "$_st_payload"

        case 22 # mkdir: "22|path"
          mkdir -p "$_st_payload"

        case 23 # rmdir: "23|path"
          rmdir "$_st_payload"

        case 24 # create file: "24|path"
          : > "$_st_payload"

        case 25 # remove file: "25|path"
          rm -f "$_st_payload"

        case 26 # copy: "26|src dest"
          eval "cp -- $_st_payload"

        case 27 # move/rename: "27|old new"
          eval "mv -- $_st_payload"

        case 30 # raw error to stderr: "30|message"
          printf '%s\n' "$_st_payload" >&2

        case 31 # formatted error: "31|title:message:code"
          set -l _kv (string split -m 2 : "$_st_payload")
          set -l _st_t "$_kv[1]"
          set -l _st_m "$_kv[2]"
          set -l _st_c "$_kv[3]"
          printf '%s: %s (code %s)\n' "$_st_t" "$_st_m" "$_st_c" >&2

        case 32 # warning: "32|message"
          printf 'warning: %s\n' "$_st_payload" >&2

        case 33 # info: "33|message"
          printf 'info: %s\n' "$_st_payload" >&2

        case 34 # success: "34|message"
          printf 'success: %s\n' "$_st_payload" >&2
      end
    end
  end
end
