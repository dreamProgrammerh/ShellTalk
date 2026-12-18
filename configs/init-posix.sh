# ShellTalk v2 wrapper for posix sh.
# Control channel: stderr.  Dispatch: exit code <%code%> (69).
if [ -z "${_<%unique%>_guard:-}" ]; then
  _<%unique%>_guard=1
  <%name%>() {
    # Session-level clear: remove this wrapper from the current shell session.
    if [ "$1" = "<%end-flag%>" ]; then
      unset -f <%name%>
      unset _<%unique%>_guard
      printf '%s\n' <%end-msg%>
      return 0
    fi

    local _st_stderr
    _st_stderr=$(command "<%program%>" "$@" 2>&1 1>/dev/tty)
    local _st_code=$?

    # Not a ShellTalk protocol response: pass through stderr and exit code
    if [ "$_st_code" -ne <%code%> ]; then
      if [ -n "$_st_stderr" ]; then
        printf '%s\n' "$_st_stderr" >&2
      fi
      return "$_st_code"
    fi

    # Empty stderr: nothing to process
    [ -z "$_st_stderr" ] && return 0

    # ---- v2 protocol: unified code, opcode-prefixed lines ----
    local _st_line _st_op _st_payload _st_t _st_r _st_c _st_m
    while IFS= read -r _st_line || [ -n "$_st_line" ]; do
      [ -n "$_st_line" ] || continue
      [ "${#_st_line}" -ge 3 ] || continue
      [ "${_st_line:2:1}" = "|" ] || continue

      _st_op="${_st_line:0:2}"
      _st_payload="${_st_line:3}"

      # 0x opcodes: no payload needed
      case "$_st_op" in
        00) # ping: no-op
          continue ;;
        01) # self-uninstall
          unset -f <%name%>
          unset _<%unique%>_guard
          printf '%s\n' <%end-msg%>
          return 0 ;;
        02) # self-update: reload init script
          unset _<%unique%>_guard
          eval "$(command <%name%> <%start-flag%>sh)"
          return 0 ;;
        *) ;;
      esac

      # Empty payload: 1x/2x/3x opcodes need one
      [ -z "$_st_payload" ] && continue

      # 1x/2x/3x opcodes: payload required
      case "$_st_op" in
        10) # set env var: "10|KEY=VALUE"
          case "$_st_payload" in
            *=*) export "$_st_payload" ;;
          esac ;;
        11) # unset env var: "11|KEY"
          unset "$_st_payload" ;;
        12) # append to PATH: "12|/path"
          export PATH="$PATH:$_st_payload" ;;
        13) # prepend to PATH: "13|/path"
          export PATH="$_st_payload:$PATH" ;;
        14) # write var to file: "14|KEY:/path/to/file"
          _st_var="${_st_payload%%:*}"
          _st_file="${_st_payload#*:}"
          [ -n "$_st_var" ] && [ -n "$_st_file" ] && printf '%s\n' "${!_st_var}" > "$_st_file" ;;
        15) # reload env from file: "15|/path/to/file"
          [ -f "$_st_payload" ] && {
            set -a
            . "$_st_payload"
            set +a
          } ;;
        20) # raw command: "20|command"
          eval "$_st_payload" ;;
        21) # cross-shell cd: "21|/dir"
          cd "$_st_payload" ;;
        22) # mkdir: "22|path"
          mkdir -p "$_st_payload" ;;
        23) # rmdir: "23|path"
          rmdir "$_st_payload" ;;
        24) # create file: "24|path"
          : > "$_st_payload" ;;
        25) # remove file: "25|path"
          rm -f "$_st_payload" ;;
        26) # copy: "26|'src' 'dest'"
          eval "cp -- $_st_payload" ;;
        27) # move/rename: "27|'old' 'new'"
          eval "mv -- $_st_payload" ;;
        30) # raw error to stderr: "30|message"
          printf '%s\n' "$_st_payload" >&2 ;;
        31) # formatted error: "31|title:message:code"
          _st_t="${_st_payload%%:*}"
          _st_r="${_st_payload#*:}"
          _st_c="${_st_r##*:}"
          _st_m="${_st_r%:*}"
          printf '%s: %s (code %s)\n' "$_st_t" "$_st_m" "$_st_c" >&2 ;;
        32) # warning: "32|message"
          printf 'warning: %s\n' "$_st_payload" >&2 ;;
        33) # info: "33|message"
          printf 'info: %s\n' "$_st_payload" >&2 ;;
        34) # success: "34|message"
          printf 'success: %s\n' "$_st_payload" >&2 ;;
        *) ;; # unknown opcode: skip
      esac
    done <<< "$_st_stderr"
  }
fi
