# Bash completion for ntws (IPv4 Network Simulator)
# Enable in current session:
#   source completions/ntws.bash
# Or use the unified helper (adds build/ to PATH too):
#   source completions/setup.sh

_ntws_complete_net_files() {
    local cur="$1"
    local prefix="${2:-}"
    local item
    local -a results=()

    while IFS= read -r item; do
        [ -n "$item" ] || continue
        if [ -d "$item" ]; then
            results+=("${prefix}${item}/")
        elif [[ "$item" == *.net ]]; then
            results+=("${prefix}${item}")
        fi
    done < <(compgen -f -- "$cur")

    COMPREPLY=("${results[@]}")
    if [ "${#COMPREPLY[@]}" -eq 1 ] && [[ "${COMPREPLY[0]}" == */ ]]; then
        compopt -o nospace 2>/dev/null || true
    fi
}

_ntws_extract_routers() {
    local net_file="$1"
    local line kw name _
    [ -r "$net_file" ] || return 0
    while IFS= read -r line; do
        line="${line%%#*}"
        read -r kw name _ <<< "$line"
        if [ "$kw" = "router" ] && [ -n "$name" ]; then
            printf '%s\n' "$name"
        fi
    done < "$net_file"
}

_ntws_extract_ips() {
    local net_file="$1"
    local line kw _r _if cidr ip
    local -a seen=()
    local s dup
    [ -r "$net_file" ] || return 0
    while IFS= read -r line; do
        line="${line%%#*}"
        read -r kw _r _if cidr _ <<< "$line"
        if [ "$kw" = "iface" ] && [[ "$cidr" == */* ]]; then
            ip="${cidr%%/*}"
            dup=0
            for s in "${seen[@]}"; do
                if [ "$s" = "$ip" ]; then
                    dup=1
                    break
                fi
            done
            if [ "$dup" -eq 0 ]; then
                seen+=("$ip")
                printf '%s\n' "$ip"
            fi
        fi
    done < "$net_file"
}

_ntws_complete() {
    local cur prev prev2
    COMPREPLY=()
    cur="${COMP_WORDS[COMP_CWORD]}"
    prev=""
    prev2=""
    if [ "$COMP_CWORD" -ge 1 ]; then
        prev="${COMP_WORDS[COMP_CWORD-1]}"
    fi
    if [ "$COMP_CWORD" -ge 2 ]; then
        prev2="${COMP_WORDS[COMP_CWORD-2]}"
    fi

    # Handle --option=value when '=' is split by COMP_WORDBREAKS
    if [ "$prev" = "=" ]; then
        case "$prev2" in
            --file)
                _ntws_complete_net_files "$cur"
                return 0
                ;;
            --ttl)
                COMPREPLY=( $(compgen -W "1 4 16 30 64" -- "$cur") )
                return 0
                ;;
            --max-ttl)
                COMPREPLY=( $(compgen -W "4 10 15 30 64" -- "$cur") )
                return 0
                ;;
            --subnet)
                return 0
                ;;
        esac
    fi

    # Handle --option=value when '=' is NOT in COMP_WORDBREAKS
    case "$cur" in
        --file=*)
            _ntws_complete_net_files "${cur#--file=}" "--file="
            return 0
            ;;
        --ttl=*)
            local val="${cur#--ttl=}"
            local n
            for n in 1 4 16 30 64; do
                if [[ "$n" == "$val"* ]]; then
                    COMPREPLY+=("--ttl=$n")
                fi
            done
            return 0
            ;;
        --max-ttl=*)
            local val="${cur#--max-ttl=}"
            local n
            for n in 4 10 15 30 64; do
                if [[ "$n" == "$val"* ]]; then
                    COMPREPLY+=("--max-ttl=$n")
                fi
            done
            return 0
            ;;
    esac

    # Values for option flags expecting an argument
    case "$prev" in
        -f|--file)
            _ntws_complete_net_files "$cur"
            return 0
            ;;
        -T|--ttl)
            COMPREPLY=( $(compgen -W "1 4 16 30 64" -- "$cur") )
            return 0
            ;;
        -m|--max-ttl)
            COMPREPLY=( $(compgen -W "4 10 15 30 64" -- "$cur") )
            return 0
            ;;
    esac

    # Scan previous words to determine active action, topology file, and positional index
    local action=""
    local net_file=""
    local has_file_flag=0
    local has_ttl_flag=0
    local has_max_ttl_flag=0
    local pos_count=0
    local i=1
    local w

    while [ "$i" -lt "$COMP_CWORD" ]; do
        w="${COMP_WORDS[i]}"
        case "$w" in
            -s|--subnet)
                action="subnet"
                ;;
            --subnet=*)
                action="subnet"
                pos_count=$((pos_count + 1))
                ;;
            -R|--routes)
                action="routes"
                ;;
            -r|--route)
                action="route"
                ;;
            -p|--ping)
                action="ping"
                ;;
            -t|--trace)
                action="trace"
                ;;
            -f|--file)
                has_file_flag=1
                if [ $((i + 1)) -lt "$COMP_CWORD" ]; then
                    if [ "${COMP_WORDS[i+1]}" = "=" ] && [ $((i + 2)) -lt "$COMP_CWORD" ]; then
                        net_file="${COMP_WORDS[i+2]}"
                        i=$((i + 2))
                    else
                        net_file="${COMP_WORDS[i+1]}"
                        i=$((i + 1))
                    fi
                fi
                ;;
            --file=*)
                has_file_flag=1
                net_file="${w#--file=}"
                ;;
            -T|--ttl)
                has_ttl_flag=1
                if [ $((i + 1)) -lt "$COMP_CWORD" ]; then
                    if [ "${COMP_WORDS[i+1]}" = "=" ] && [ $((i + 2)) -lt "$COMP_CWORD" ]; then
                        i=$((i + 2))
                    else
                        i=$((i + 1))
                    fi
                fi
                ;;
            --ttl=*)
                has_ttl_flag=1
                ;;
            -m|--max-ttl)
                has_max_ttl_flag=1
                if [ $((i + 1)) -lt "$COMP_CWORD" ]; then
                    if [ "${COMP_WORDS[i+1]}" = "=" ] && [ $((i + 2)) -lt "$COMP_CWORD" ]; then
                        i=$((i + 2))
                    else
                        i=$((i + 1))
                    fi
                fi
                ;;
            --max-ttl=*)
                has_max_ttl_flag=1
                ;;
            -h|--help|--)
                ;;
            -*)
                ;;
            *)
                if [ "$action" != "subnet" ] && [ -z "$net_file" ] && [ "$has_file_flag" -eq 0 ] && [ "$pos_count" -eq 0 ]; then
                    net_file="$w"
                else
                    pos_count=$((pos_count + 1))
                fi
                ;;
        esac
        i=$((i + 1))
    done

    # Complete flags when typing '-' or when no action flag has been chosen yet
    if [ -z "$action" ] || [[ "$cur" == -* ]]; then
        local opts=""
        if [ -z "$action" ]; then
            if [ "$has_ttl_flag" -eq 1 ]; then
                opts="-p --ping -h --help"
            elif [ "$has_max_ttl_flag" -eq 1 ]; then
                opts="-t --trace -h --help"
            elif [ "$has_file_flag" -eq 1 ]; then
                opts="-R --routes -r --route -p --ping -t --trace -h --help"
            else
                opts="-s --subnet -R --routes -r --route -p --ping -t --trace -h --help"
            fi
            if [ "$has_file_flag" -eq 0 ]; then
                opts="$opts -f --file"
            fi
            if [ "$has_ttl_flag" -eq 0 ] && [ "$has_max_ttl_flag" -eq 0 ]; then
                opts="$opts -T --ttl -m --max-ttl"
            fi
        else
            opts="-h --help"
            if [ "$action" != "subnet" ] && [ "$has_file_flag" -eq 0 ] && [ -z "$net_file" ]; then
                opts="-f --file $opts"
            fi
            if [ "$action" = "ping" ] && [ "$has_ttl_flag" -eq 0 ]; then
                opts="-T --ttl $opts"
            fi
            if [ "$action" = "trace" ] && [ "$has_max_ttl_flag" -eq 0 ]; then
                opts="-m --max-ttl $opts"
            fi
        fi
        COMPREPLY=( $(compgen -W "$opts" -- "$cur") )
        return 0
    fi

    # Context-aware positional completions for topology-based actions
    if [ "$action" = "routes" ] || [ "$action" = "route" ] || [ "$action" = "ping" ] || [ "$action" = "trace" ]; then
        if [ -z "$net_file" ]; then
            _ntws_complete_net_files "$cur"
            return 0
        fi

        if [ "$pos_count" -eq 0 ]; then
            local routers
            routers="$(_ntws_extract_routers "$net_file")"
            if [ -n "$routers" ]; then
                COMPREPLY=( $(compgen -W "$routers" -- "$cur") )
            fi
            return 0
        fi

        if [ "$pos_count" -eq 1 ] && [ "$action" != "routes" ]; then
            local ips
            ips="$(_ntws_extract_ips "$net_file")"
            if [ -n "$ips" ]; then
                COMPREPLY=( $(compgen -W "$ips" -- "$cur") )
            fi
            return 0
        fi

        if [ "$pos_count" -eq 2 ]; then
            if [ "$action" = "ping" ] && [ "$has_ttl_flag" -eq 0 ]; then
                COMPREPLY=( $(compgen -W "1 4 16 30 64 -T --ttl" -- "$cur") )
            elif [ "$action" = "trace" ] && [ "$has_max_ttl_flag" -eq 0 ]; then
                COMPREPLY=( $(compgen -W "4 10 15 30 64 -m --max-ttl" -- "$cur") )
            fi
            return 0
        fi
    fi

    return 0
}

complete -F _ntws_complete ntws ./build/ntws build/ntws ./run.sh run.sh
