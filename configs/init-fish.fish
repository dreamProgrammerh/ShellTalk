if not set -q _ST_guard
  set -g _ST_guard 1
  function _ST_name
    if test "$argv[1]" = "_ST_clear"
      functions -e _ST_name
      set -e _ST_guard
      echo "_ST_clear_msg"
      return 0
    end
    set -l _st_stderr (command _ST_name $argv 2>&1 >/dev/tty)
    set -l _st_code $status
    if test "$_st_code" -eq $_ST_env_code
      if test -n "$_st_stderr"
        for _st_line in $_st_stderr
          if test -n "$_st_line"
            set -l _kv (string split -m 1 = "$_st_line")
            if test (count $_kv) -ge 2
              set -gx "$_kv[1]" "$_kv[2]"
            end
          end
        end
      end
      return 0
    else if test "$_st_code" -eq $_ST_exe_code
      if test -n "$_st_stderr"
        set -l _st_cmd ""
        for _st_line in $_st_stderr
          if string match -q '*\\' "$_st_line"
            set _st_cmd "$_st_cmd"(string replace -r '\\$' '' "$_st_line")
          else
            set _st_cmd "$_st_cmd""$_st_line"
            eval "$_st_cmd"
            set _st_cmd ""
          end
        end
        if test -n "$_st_cmd"
          eval "$_st_cmd"
        end
      end
      return 0
    else
      if test -n "$_st_stderr"
        for _st_line in $_st_stderr
          printf '%s\n' "$_st_line" >&2
        end
      end
      return $_st_code
    end
  end
end
