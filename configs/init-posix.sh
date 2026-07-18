if [ -z "${_ST_guard:-}" ]; then
  _ST_guard=1
  _ST_name() {
    if [ "$1" = "_ST_clear" ]; then
      unset -f _ST_name
      unset _ST_guard
      printf "_ST_clear_msg\n"
      return 0
    fi
    _st_stderr=$(command _ST_name "$@" 2>&1 1>/dev/tty)
    _st_code=$?
    if [ "$_st_code" -eq $_ST_env_code ]; then
      if [ -n "$_st_stderr" ]; then
        _st_tmp="${TMPDIR:-/tmp}/_st_$$"
        printf '%s\n' "$_st_stderr" > "$_st_tmp"
        while IFS= read -r _st_line || [ -n "$_st_line" ]; do
          export "$_st_line"
        done < "$_st_tmp"
        rm -f "$_st_tmp"
      fi
      return 0
    elif [ "$_st_code" -eq $_ST_exe_code ]; then
      if [ -n "$_st_stderr" ]; then
        _st_tmp="${TMPDIR:-/tmp}/_st_$$"
        printf '%s\n' "$_st_stderr" > "$_st_tmp"
        _st_cmd=""
        while IFS= read -r _st_line || [ -n "$_st_line" ]; do
          case "$_st_line" in
            *\\)
              _st_cmd="${_st_cmd}${_st_line%\\}"
              ;;
            *)
              _st_cmd="${_st_cmd}${_st_line}"
              eval "$_st_cmd"
              _st_cmd=""
              ;;
          esac
        done < "$_st_tmp"
        if [ -n "$_st_cmd" ]; then
          eval "$_st_cmd"
        fi
        rm -f "$_st_tmp"
      fi
      return 0
    else
      if [ -n "$_st_stderr" ]; then
        printf '%s\n' "$_st_stderr" >&2
      fi
      return "$_st_code"
    fi
  }
fi