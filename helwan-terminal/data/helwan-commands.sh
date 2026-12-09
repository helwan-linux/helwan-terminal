#!/usr/bin/env bash
# ==========================================================================
#  Helwan Terminal - universal shell environment (bash)
#  يعمل تلقائياً مع Arch / Debian / Ubuntu / Fedora / openSUSE / Alpine / Void
#  Override with:  HELWAN_PM=pacman|apt|dnf|yum|zypper|apk|xbps
#                  HELWAN_ASSUME_YES=1   (no confirmation prompts)
#                  HELWAN_FANCY_PROMPT=0 (keep your own prompt)
# ==========================================================================

# --------------------------------------------------------------------------
# 0. تحميل إعدادات النظام ثم إعدادات المستخدم
#    (--rcfile يتخطى /etc/bash.bashrc، وفيه bash-completion على Arch/Debian)
# --------------------------------------------------------------------------
if [ -r /etc/bash.bashrc ]; then
    # shellcheck disable=SC1091
    . /etc/bash.bashrc
fi
if [ -r "$HOME/.bashrc" ]; then
    # shellcheck disable=SC1091
    . "$HOME/.bashrc"
fi

# إكمال تلقائي لكل البرامج المثبتة (إن لم يحمّله النظام/المستخدم)
if ! shopt -oq posix 2>/dev/null && ! declare -F _init_completion >/dev/null 2>&1; then
    for __hl_f in /usr/share/bash-completion/bash_completion /etc/bash_completion; do
        if [ -r "$__hl_f" ]; then
            # shellcheck disable=SC1090
            . "$__hl_f"
            break
        fi
    done
    unset __hl_f
fi

export HELWAN_TERMINAL=1
shopt -s checkwinsize histappend cmdhist 2>/dev/null
: "${HISTCONTROL:=ignoreboth}"

# --------------------------------------------------------------------------
# 1. مظهر: ألوان + برومبت + عنوان التبويب + مجلد التبويب (OSC 7)
# --------------------------------------------------------------------------
if command ls --color=auto / >/dev/null 2>&1 && ! alias ls >/dev/null 2>&1; then
    alias ls='ls --color=auto'
fi
if ! alias grep >/dev/null 2>&1; then alias grep='grep --color=auto'; fi
if ! alias diff >/dev/null 2>&1 && command diff --color=auto /dev/null /dev/null >/dev/null 2>&1; then
    alias diff='diff --color=auto'
fi
if ! command -v ll >/dev/null 2>&1 && ! alias ll >/dev/null 2>&1; then alias ll='ls -alF'; fi
export GCC_COLORS="${GCC_COLORS:-error=01;31:warning=01;35:note=01;36:caret=01;32:locus=01:quote=01}"
export LESS="${LESS:--R}"
if [ -z "${LESS_TERMCAP_md-}" ]; then   # man pages ملونة
    export LESS_TERMCAP_md=$'\e[1;36m' LESS_TERMCAP_me=$'\e[0m' \
           LESS_TERMCAP_us=$'\e[1;33m' LESS_TERMCAP_ue=$'\e[0m' \
           LESS_TERMCAP_so=$'\e[1;44;97m' LESS_TERMCAP_se=$'\e[0m'
fi

# إضافة دالة إلى PROMPT_COMMAND (نصاً كان أو مصفوفة) بدون مسح ما فيه
__hl_prepend_pc() {
    if [[ $(declare -p PROMPT_COMMAND 2>/dev/null) == "declare -a"* ]]; then
        PROMPT_COMMAND=("$1" "${PROMPT_COMMAND[@]}")
    else
        PROMPT_COMMAND="$1${PROMPT_COMMAND:+;$PROMPT_COMMAND}"
    fi
}

__hl_osc7() {
    local LC_ALL=C str="$PWD" i c out=""
    for ((i = 0; i < ${#str}; i++)); do
        c=${str:i:1}
        case $c in
            [a-zA-Z0-9/._~-]) out+=$c ;;
            *) printf -v c '%%%02X' "'$c"; out+=$c ;;
        esac
    done
    printf '\e]7;file://%s%s\a' "${HOSTNAME:-}" "$out"
}

__hl_prompt() {
    local rc=$?
    [[ $TERM == xterm* || $TERM == vte* ]] && printf '\e]0;%s@%s: %s\a' "${USER:-$(id -un)}" "${HOSTNAME%%.*}" "${PWD/#$HOME/\~}"
    local arrow='>' col='1;32' status='' git=''
    [[ ${LC_ALL:-${LC_CTYPE:-${LANG:-}}} == *[Uu][Tt][Ff]* ]] && arrow='❯'
    if ((rc != 0)); then col='1;31'; status="\[\e[1;31m\][$rc]\[\e[0m\] "; fi
    if command -v git >/dev/null 2>&1; then
        local b
        b=$(git symbolic-ref --short -q HEAD 2>/dev/null || git rev-parse --short HEAD 2>/dev/null)
        [ -n "$b" ] && git=" \[\e[1;35m\]($b)\[\e[0m\]"
    fi
    local who='\[\e[1;36m\]\u\[\e[0m\]@\[\e[1;34m\]\h\[\e[0m\]'
    ((EUID == 0)) && who='\[\e[1;31m\]\u\[\e[0m\]@\[\e[1;34m\]\h\[\e[0m\]'
    PS1="${status}${who} \[\e[1;33m\]\w\[\e[0m\]${git}\n\[\e[${col}m\]${arrow}\[\e[0m\] "
}

# لا نكتب فوق برومبت المستخدم لو كان مخصصاً (ألوان / starship / powerline ...)
if ! declare -F __vte_osc7 >/dev/null 2>&1 && ! declare -F __vte_prompt_command >/dev/null 2>&1; then
    __hl_prepend_pc __hl_osc7
fi
if [ "${HELWAN_FANCY_PROMPT:-1}" != 0 ] \
   && [[ $PS1 != *$'\e['* && $PS1 != *'\033['* && $PS1 != *'\e['* && $PS1 != *'\['* && $PS1 != *'$('* ]] \
   && [[ ${PROMPT_COMMAND-} != *starship* && ${PROMPT_COMMAND-} != *posh* && ${PROMPT_COMMAND-} != *powerline* ]] \
   && [ -z "${STARSHIP_SESSION_KEY-}" ]; then
    __hl_prepend_pc __hl_prompt
fi

# --------------------------------------------------------------------------
# 2. اكتشاف تلقائي: مدير الحزم / صلاحيات الجذر / مساعد AUR
# --------------------------------------------------------------------------
__hl_detect_pm() {
    if [ -n "${HELWAN_PM:-}" ]; then _HL_PM=$HELWAN_PM; return; fi
    local p
    for p in pacman apt dnf zypper apk xbps-install yum apt-get; do
        if command -v "$p" >/dev/null 2>&1; then
            case $p in xbps-install) _HL_PM=xbps ;; apt-get) _HL_PM=apt ;; *) _HL_PM=$p ;; esac
            return
        fi
    done
    _HL_PM=none
}
__hl_detect_pm

__hl_aur_helper() {
    local h
    for h in yay paru pikaur trizen; do
        command -v "$h" >/dev/null 2>&1 && { printf '%s' "$h"; return 0; }
    done
    return 1
}

__hl_su() {
    if [ "$(id -u)" -eq 0 ]; then "$@"
    elif command -v sudo  >/dev/null 2>&1; then sudo "$@"
    elif command -v doas  >/dev/null 2>&1; then doas "$@"
    elif command -v pkexec >/dev/null 2>&1; then pkexec "$@"
    else echo "Helwan: root privileges needed but sudo/doas/pkexec not found." >&2; return 1
    fi
}

__hl_unsupported() { echo "Helwan: '$1' is not supported with package manager '$_HL_PM'." >&2; return 1; }
__hl_need_args()   { echo "Usage: $1 <package...>" >&2; return 2; }
__hl_grep_i()      { local pat=$1; shift; grep -i -- "$pat"; }

# --------------------------------------------------------------------------
# 3. أوامر الحزم (نفس السلوك الأصلي لكن لكل مدير حزم)
# --------------------------------------------------------------------------
__hl_pm() {
    local verb=$1 y=""; shift
    local assume=${HELWAN_ASSUME_YES:-}
    case $_HL_PM in
    pacman)
        [ -n "$assume" ] && y=--noconfirm
        case $verb in
            sync)           __hl_su pacman -Sy $y ;;
            update|upgrade) __hl_su pacman -Syu $y ;;
            install)        (($#)) || { __hl_need_args install; return; }; __hl_su pacman -S $y "$@" ;;
            reinstall)      (($#)) || { __hl_need_args reinstall; return; }; __hl_su pacman -S $y "$@" ;;
            remove)         (($#)) || { __hl_need_args remove; return; }; __hl_su pacman -R $y "$@" ;;
            autoremove)     if (($#)); then __hl_su pacman -Rns $y "$@"; else __hl_pm remove_orphans; fi ;;
            search)         pacman -Ss "$@" ;;
            search_local)   pacman -Qs "$@" ;;
            pkg_info)       pacman -Qi "$@" ;;
            list_installed) pacman -Qe "$@" ;;
            list_files)     pacman -Ql "$@" ;;
            local_install)  __hl_su pacman -U $y "$@" ;;
            clr_cache)      __hl_su pacman -Scc ;;
            clean_cache_all) __hl_su pacman -Scc --noconfirm ;;
            orphans)        pacman -Qdtq ;;
            remove_orphans)
                local o; o=$(pacman -Qdtq 2>/dev/null)
                if [ -z "$o" ]; then echo "No orphaned packages found."
                else
                    # shellcheck disable=SC2086
                    __hl_su pacman -Rns $y $o
                fi ;;
            keys)           __hl_su pacman-key "$@" ;;
            unlock)
                if pgrep -x pacman >/dev/null 2>&1; then echo "pacman is running; not removing the lock." >&2; return 1
                elif [ -f /var/lib/pacman/db.lck ]; then __hl_su rm -f /var/lib/pacman/db.lck && echo "Pacman database lock removed."
                else echo "No Pacman database lock found."; fi ;;
            *) __hl_unsupported "$verb" ;;
        esac ;;
    apt)
        [ -n "$assume" ] && y=-y
        case $verb in
            sync)           __hl_su apt update ;;
            update|upgrade) __hl_su apt update && __hl_su apt upgrade $y ;;
            install)        (($#)) || { __hl_need_args install; return; }; __hl_su apt install $y "$@" ;;
            reinstall)      (($#)) || { __hl_need_args reinstall; return; }; __hl_su apt install --reinstall $y "$@" ;;
            remove)         (($#)) || { __hl_need_args remove; return; }; __hl_su apt remove $y "$@" ;;
            autoremove)     if (($#)); then __hl_su apt purge --auto-remove $y "$@"; else __hl_su apt autoremove --purge $y; fi ;;
            search)         apt search "$@" ;;
            search_local)   dpkg -l | __hl_grep_i "${1:-.}" ;;
            pkg_info)       apt show "$@" ;;
            list_installed) apt-mark showmanual ;;
            list_files)     dpkg -L "$@" ;;
            local_install)
                local a args=()
                for a in "$@"; do [[ $a != */* && -f $a ]] && a=./$a; args+=("$a"); done
                __hl_su apt install $y "${args[@]}" ;;
            clr_cache|clean_cache_all) __hl_su apt clean ;;
            orphans)        apt-get -s autoremove 2>/dev/null | grep '^Remv' ;;
            remove_orphans) __hl_su apt autoremove --purge $y ;;
            keys)           command -v apt-key >/dev/null 2>&1 && __hl_su apt-key "$@" || __hl_unsupported keys ;;
            unlock)
                if pgrep -x 'apt|apt-get|dpkg|aptitude' >/dev/null 2>&1; then echo "apt/dpkg is running; not removing locks." >&2; return 1; fi
                __hl_su rm -f /var/lib/dpkg/lock /var/lib/dpkg/lock-frontend /var/lib/apt/lists/lock /var/cache/apt/archives/lock \
                    && echo "APT/dpkg locks removed." ;;
            *) __hl_unsupported "$verb" ;;
        esac ;;
    dnf|yum)
        local m=$_HL_PM
        [ -n "$assume" ] && y=-y
        case $verb in
            sync)           __hl_su "$m" makecache ;;
            update|upgrade) __hl_su "$m" upgrade $y ;;
            install)        (($#)) || { __hl_need_args install; return; }; __hl_su "$m" install $y "$@" ;;
            reinstall)      (($#)) || { __hl_need_args reinstall; return; }; __hl_su "$m" reinstall $y "$@" ;;
            remove)         (($#)) || { __hl_need_args remove; return; }; __hl_su "$m" remove $y "$@" ;;
            autoremove)     if (($#)); then __hl_su "$m" remove $y "$@"; else __hl_su "$m" autoremove $y; fi ;;
            search)         "$m" search "$@" ;;
            search_local)   rpm -qa | __hl_grep_i "${1:-.}" ;;
            pkg_info)       "$m" info "$@" ;;
            list_installed) if [ "$m" = dnf ]; then dnf history userinstalled; else "$m" list installed; fi ;;
            list_files)     rpm -ql "$@" ;;
            local_install)  __hl_su "$m" install $y "$@" ;;
            clr_cache|clean_cache_all) __hl_su "$m" clean all ;;
            orphans)        if [ "$m" = dnf ]; then dnf repoquery --unneeded; else __hl_unsupported orphans; fi ;;
            remove_orphans) __hl_su "$m" autoremove $y ;;
            keys)           __hl_su rpm "$@" ;;
            unlock)
                if pgrep -x "$m" >/dev/null 2>&1; then echo "$m is running; not removing locks." >&2; return 1; fi
                __hl_su rm -f /var/cache/dnf/metadata_lock.pid /var/run/dnf.pid && echo "DNF locks removed." ;;
            *) __hl_unsupported "$verb" ;;
        esac ;;
    zypper)
        [ -n "$assume" ] && y=-n
        case $verb in
            sync)           __hl_su zypper refresh ;;
            update|upgrade) __hl_su zypper $y dup ;;
            install)        (($#)) || { __hl_need_args install; return; }; __hl_su zypper $y install "$@" ;;
            reinstall)      (($#)) || { __hl_need_args reinstall; return; }; __hl_su zypper $y install --force "$@" ;;
            remove)         (($#)) || { __hl_need_args remove; return; }; __hl_su zypper $y remove "$@" ;;
            autoremove)     if (($#)); then __hl_su zypper $y remove --clean-deps "$@"; else __hl_pm remove_orphans; fi ;;
            search)         zypper search "$@" ;;
            search_local)   zypper search --installed-only "$@" ;;
            pkg_info)       zypper info "$@" ;;
            list_installed) zypper search --installed-only ;;
            list_files)     rpm -ql "$@" ;;
            local_install)  __hl_su zypper $y install "$@" ;;
            clr_cache|clean_cache_all) __hl_su zypper clean --all ;;
            orphans)        zypper packages --unneeded ;;
            remove_orphans) echo "Review with 'orphans', then: remove --clean-deps <pkg>"; zypper packages --unneeded ;;
            unlock)
                if pgrep -x zypper >/dev/null 2>&1; then echo "zypper is running; not removing the lock." >&2; return 1; fi
                __hl_su rm -f /run/zypp.pid /var/run/zypp.pid && echo "Zypper lock removed." ;;
            *) __hl_unsupported "$verb" ;;
        esac ;;
    apk)
        case $verb in
            sync)           __hl_su apk update ;;
            update|upgrade) __hl_su apk update && __hl_su apk upgrade ;;
            install)        (($#)) || { __hl_need_args install; return; }; __hl_su apk add "$@" ;;
            reinstall)      (($#)) || { __hl_need_args reinstall; return; }; __hl_su apk fix --reinstall "$@" ;;
            remove)         (($#)) || { __hl_need_args remove; return; }; __hl_su apk del "$@" ;;
            autoremove)     (($#)) || { __hl_unsupported autoremove; return; }; __hl_su apk del "$@" ;;
            search)         apk search "$@" ;;
            search_local)   apk info | __hl_grep_i "${1:-.}" ;;
            pkg_info)       apk info -a "$@" ;;
            list_installed) apk info ;;
            list_files)     apk info -L "$@" ;;
            local_install)  __hl_su apk add --allow-untrusted "$@" ;;
            clr_cache|clean_cache_all) __hl_su apk cache clean ;;
            *) __hl_unsupported "$verb" ;;
        esac ;;
    xbps)
        [ -n "$assume" ] && y=-y
        case $verb in
            sync)           __hl_su xbps-install -S ;;
            update|upgrade) __hl_su xbps-install -Su $y ;;
            install)        (($#)) || { __hl_need_args install; return; }; __hl_su xbps-install $y "$@" ;;
            reinstall)      (($#)) || { __hl_need_args reinstall; return; }; __hl_su xbps-install -f $y "$@" ;;
            remove)         (($#)) || { __hl_need_args remove; return; }; __hl_su xbps-remove $y "$@" ;;
            autoremove)     if (($#)); then __hl_su xbps-remove -R $y "$@"; else __hl_su xbps-remove -o $y; fi ;;
            search)         xbps-query -Rs "$@" ;;
            search_local)   xbps-query -l | __hl_grep_i "${1:-.}" ;;
            pkg_info)       xbps-query -RS "$@" ;;
            list_installed) xbps-query -m ;;
            list_files)     xbps-query -f "$@" ;;
            clr_cache|clean_cache_all) __hl_su xbps-remove -O ;;
            orphans)        xbps-query -O ;;
            remove_orphans) __hl_su xbps-remove -o $y ;;
            *) __hl_unsupported "$verb" ;;
        esac ;;
    *)
        echo "Helwan: no supported package manager found (set HELWAN_PM)." >&2; return 1 ;;
    esac
}

# --------------------------------------------------------------------------
# 4. دوال حلوان (الأسماء الأصلية محفوظة)
# --------------------------------------------------------------------------
helwan_version_print()   { cat /etc/os-release; }
helwan_sync()            { __hl_pm sync; }
helwan_install()         { __hl_pm install "$@"; }
helwan_update()          { __hl_pm update; }
helwan_upgrade()         { __hl_pm upgrade; }
helwan_reinstall()       { __hl_pm reinstall "$@"; }
helwan_search()          { __hl_pm search "$@"; }
helwan_search_local()    { __hl_pm search_local "$@"; }
helwan_pkg_info()        { __hl_pm pkg_info "$@"; }
helwan_local_install()   { __hl_pm local_install "$@"; }
helwan_clr_cache()       { __hl_pm clr_cache; }
helwan_clean_cache_all() { __hl_pm clean_cache_all; }
helwan_unlock()          { __hl_pm unlock; }
helwan_remove()          { __hl_pm remove "$@"; }
helwan_autoremove()      { __hl_pm autoremove "$@"; }
helwan_list_installed()  { __hl_pm list_installed "$@"; }
helwan_list_files()      { __hl_pm list_files "$@"; }
helwan_orphans()         { __hl_pm orphans; }
helwan_remove_orphans()  { __hl_pm remove_orphans; }
helwan_keys()            { __hl_pm keys "$@"; }

helwan_info()    { uname -a; }
helwan_system() {
    echo "=== Helwan Linux System ==="
    echo "User: $(command whoami)"
    echo "Hostname: $(hostname 2>/dev/null || cat /etc/hostname 2>/dev/null)"
    echo "Kernel: $(uname -r)"
    echo "Architecture: $(uname -m)"
    echo "Uptime: $(uptime -p 2>/dev/null || uptime)"
    echo "Package manager: $_HL_PM"
}
helwan_whoami()  { command whoami; }
helwan_history() { builtin history; }
helwan_clear()   { command clear; }
helwan_processes() { ps aux "$@"; }
helwan_ports()   { ss -tuln "$@"; }
helwan_ip()      { command ip a "$@"; }
helwan_net()     { command ip link show; }
helwan_ping_host() { ping -c 4 "$@"; }
helwan_disk()    { df -h "$@"; }
helwan_disks_list() { lsblk "$@"; }
helwan_memory()  { free -h "$@"; }
helwan_modules() { lsmod "$@"; }

helwan_logs() {
    if command -v journalctl >/dev/null 2>&1; then journalctl -b "$@"
    else tail -n 200 /var/log/messages /var/log/syslog 2>/dev/null; fi
}

helwan_shutdown() {
    local b; b=$(type -P shutdown) || b=
    if [ -n "$b" ]; then __hl_su "$b" now; else __hl_su systemctl poweroff; fi
}
helwan_reboot() {
    local b; b=$(type -P reboot) || b=
    if [ -n "$b" ]; then __hl_su "$b"; else __hl_su systemctl reboot; fi
}

# systemctl: الصلاحيات فقط للأوامر التي تغيّر شيئاً
helwan_service() {
    if ! command -v systemctl >/dev/null 2>&1; then command service "$@"; return; fi
    case ${1:-} in
        start|stop|restart|reload|try-restart|reload-or-restart|enable|disable|reenable|mask|unmask|\
        daemon-reload|daemon-reexec|edit|set-default|isolate|kill|reset-failed|link|revert|preset)
            __hl_su systemctl "$@" ;;
        *) systemctl "$@" ;;
    esac
}

# AUR (Arch فقط): yay / paru / pikaur / trizen تلقائياً
__hl_aur() {
    local verb=$1 h; shift
    if [ "$_HL_PM" != pacman ]; then echo "Error: AUR is only available on Arch-based systems." >&2; return 1; fi
    if ! h=$(__hl_aur_helper); then echo "Error: no AUR helper (yay/paru/pikaur/trizen) is installed." >&2; return 1; fi
    case $verb in
        install) "$h" -S "$@" ;;
        search)  "$h" -Ss "$@" ;;
        update)  "$h" -Syu ;;
        list)    "$h" -Qm "$@" ;;
        remove)  "$h" -Rns "$@" ;;
    esac
}
helwan_aur_install() { __hl_aur install "$@"; }
helwan_aur_search()  { __hl_aur search "$@"; }
helwan_aur_update()  { __hl_aur update; }
helwan_aur_list()    { __hl_aur list "$@"; }
helwan_aur_remove()  { __hl_aur remove "$@"; }

helwan_help() {
    echo
    echo "    Package manager: $_HL_PM$(h=$(__hl_aur_helper 2>/dev/null) && printf ' (AUR: %s)' "$h")"
    echo "    Real system commands (ip, install, sync, service, shutdown, help ...) still work with their normal arguments."
    cat << 'EOF'

    you can use ; for sequential commands 
    ---------------------------------------
    update ; search firefox
    مساعدة ; تحديث ; تثبيت (اسم الحزمة)        
    sincronizar ; actualizar ; buscar firefox
    同步 ; 更新 ; 搜索 firefox

    
┌────────────────────────────────────────────────────────────────────────┐
│                      HELWAN LINUX TERMINAL HELP                        │
├────────────────────┬────────────────────┬──────────────────┬───────────┤
│ English            │ العربية            │ Español          │ 中文      │
├────────────────────┼────────────────────┼──────────────────┼───────────┤
│ version            │ الإصدار            │ versión          │ 版本      │
│ sync               │ مزامنة             │ sincronizar      │ 同步      │
│ update             │ تحديث              │ actualizar       │ 更新      │
│ upgrade            │ ترقية              │ actualizar       │ 升级      │
│ install <pkg>      │ تثبيت <حزمة>       │ instalar         │ 安装      │
│ reinstall <pkg>    │ إعادة_تثبيت        │ reinstalar       │ 重新安装  │
│ remove <pkg>       │ حذف <حزمة>         │ eliminar         │ 删除      │
│ search <pkg>       │ بحث <حزمة>         │ buscar           │ 搜索      │
│ search_local       │ بحث_محلي           │ buscar_local     │ 本地搜索  │
│ list_installed     │ قائمة_المثبتات     │ lista_instalados │ 已安装    │
│ list_files <pkg>   │ ملفات_الحزمة       │ lista_archivos   │ 软件包文件│
│ pkg_info <pkg>     │ معلومات_الحزمة     │ info_paquete     │ 软件包信息│
│ local_install      │ تثبيت_محلي         │ instalar_local   │ 本地安装  │
│ clr_cache          │ تفريغ_التخزين_المؤقت│ limpiar_cache    │ 清理缓存  │
│ clean_cache_all    │ تفريغ_الكاش_كامل   │ limpiar_completo │ 完全清理缓存│
│ unlock             │ فك_القفل           │ desbloquear      │ 解锁      │
│ autoremove         │ تنظيف_المخلفات     │ limpiar_auto     │ 自动清理  │
│ helwan             │ حلوان              │ helwán           │ 赫尔万    │
│ system             │ نظام               │ sistema          │ 系统      │
│ user               │ المستخدم           │ usuario          │ 用户      │
│ history_list       │ سجل                │ historial        │ 历史      │
│ clear_screen       │ مسح                │ limpiar          │ 清屏      │
│ help               │ مساعدة             │ ayuda            │ 帮助      │
├────────────────────┴────────────────────┴──────────────────┴───────────┤
│                          AUR COMMANDS (YAY)                            │
├────────────────────┬────────────────────┬──────────────────┬───────────┤
│ aur_install <pkg>  │ تثبيت_اور          │ aur_instalar     │ AUR安装   │
│ aur_remove <pkg>   │ حذف_اور            │ aur_eliminar     │ AUR删除   │
│ aur_search <pkg>   │ بحث_اور            │ aur_buscar       │ AUR搜索   │
│ aur_update         │ تحديث_اور          │ aur_actualizar   │ AUR更新   │
│ aur_list           │ قائمة_اور          │ aur_lista        │ AUR列表   │
├────────────────────┴────────────────────┴──────────────────┴───────────┤
│                          ADVANCED COMMANDS                             │
├────────────────────┬────────────────────┬──────────────────┬───────────┤
│ orphans            │ يتيمة              │ huérfanos        │ 孤儿      │
│ remove_orphans     │ حذف_اليتيمة       │ eliminar_huerfano│ 删除孤儿  │
│ service            │ خدمة               │ servicio         │ 服务      │
│ logs               │ سجلات              │ registros        │ 日志      │
│ keys               │ مفاتيح             │ llaves           │ 密钥      │
│ net                │ شبكة               │ red              │ 网络      │
│ disk               │ أقراص              │ disco            │ 磁盘      │
│ disks_list         │ قائمة_الأقراص      │ lista_discos     │ 磁盘列表  │
│ memory             │ ذاكرة              │ memoria          │ 内存      │
│ modules            │ وحدات              │ módulos          │ 内核模块  │
│ processes          │ العمليات           │ procesos         │ 进程      │
│ ports              │ المنافذ            │ puertos          │ 端口      │
│ ip                 │ آي_بي              │ ip               │ IP地址    │
│ ping_host          │ بينج               │ ping_host        │ 持续ping  │
│ shutdown           │ إيقاف_التشغيل      │ apagar           │ 关机      │
│ reboot             │ إعادة_تشغيل        │ reiniciar        │ 重启      │
└────────────────────────────────────────────────────────────────────────┘
EOF
}

# --------------------------------------------------------------------------
# 5. الأسماء متعددة اللغات (عربي / English / Español / 中文)
# --------------------------------------------------------------------------
__hl_alias() {
    local target=$1 n; shift
    for n in "$@"; do
        unalias "$n" 2>/dev/null   # لو عند المستخدم alias بنفس الاسم يكسر تعريف الدالة
        eval "$n() { $target \"\$@\"; }"
    done
}
__hl_alias helwan_version_print version الاصدار versión 版本
__hl_alias helwan_sync مزامنة sincronizar 同步
__hl_alias helwan_install تثبيت instalar 安装
__hl_alias helwan_update update تحديث actualizar 更新
__hl_alias helwan_upgrade upgrade ترقية actualizar_sistema 升级
__hl_alias helwan_reinstall reinstall إعادة_تثبيت reinstalar 重新安装
__hl_alias helwan_search search بحث buscar 搜索
__hl_alias helwan_search_local search_local بحث_محلي buscar_local 本地搜索
__hl_alias helwan_list_installed list_installed قائمة_المثبتات lista_instalados 已安装
__hl_alias helwan_list_files list_files ملفات_الحزمة lista_archivos 软件包文件
__hl_alias helwan_pkg_info pkg_info معلومات_الحزمة info_paquete 软件包信息
__hl_alias helwan_local_install local_install تثبيت_محلي instalar_local 本地安装
__hl_alias helwan_clr_cache clr_cache تفريغ_التخزين_المؤقت limpiar_cache 清理缓存
__hl_alias helwan_clean_cache_all clean_cache_all تفريغ_الكاش_كامل limpiar_completo 完全清理缓存
__hl_alias helwan_unlock unlock فك_القفل desbloquear 解锁
__hl_alias helwan_remove remove حذف eliminar 删除
__hl_alias helwan_autoremove autoremove تنظيف_المخلفات limpiar_auto 自动清理
__hl_alias helwan_info helwan حلوان helwán 赫尔万
__hl_alias helwan_system system نظام sistema 系统
__hl_alias helwan_whoami user المستخدم usuario 用户
__hl_alias helwan_history history_list سجل historial 历史
__hl_alias helwan_clear clear_screen مسح limpiar 清屏
__hl_alias helwan_help مساعدة ayuda 帮助
__hl_alias helwan_orphans orphans يتيمة huérfanos 孤儿
__hl_alias helwan_remove_orphans remove_orphans حذف_اليتيمة eliminar_huerfano 删除孤儿
__hl_alias helwan_service خدمة servicio 服务
__hl_alias helwan_logs logs سجلات registros 日志
__hl_alias helwan_keys keys مفاتيح llaves 密钥
__hl_alias helwan_net شبكة 网络
__hl_alias helwan_disk disk أقراص disco 磁盘
__hl_alias helwan_disks_list disks_list قائمة_الأقراص lista_discos 磁盘列表
__hl_alias helwan_memory memory ذاكرة memoria 内存
__hl_alias helwan_modules modules وحدات módulos 内核模块
__hl_alias helwan_processes processes العمليات procesos 进程
__hl_alias helwan_ports ports المنافذ puertos 端口
__hl_alias helwan_ip آي_بي ip_red IP地址
__hl_alias helwan_ping_host ping_host بينج 持续ping
__hl_alias helwan_shutdown إيقاف_التشغيل apagar 关机
__hl_alias helwan_reboot إعادة_تشغيل reiniciar 重启
__hl_alias helwan_aur_install aur_install تثبيت_اور aur_instalar AUR安装
__hl_alias helwan_aur_remove aur_remove حذف_اور aur_eliminar AUR删除
__hl_alias helwan_aur_search aur_search بحث_اور aur_buscar AUR搜索
__hl_alias helwan_aur_update aur_update تحديث_اور aur_actualizar AUR更新
__hl_alias helwan_aur_list aur_list قائمة_اور aur_lista AUR列表

# --------------------------------------------------------------------------
# 6. أسماء تتعارض مع أوامر النظام الحقيقية: نحافظ على الأمر الأصلي
#    (إن كانت الوسائط تخص الأمر الحقيقي نمررها له كما هي)
# --------------------------------------------------------------------------
unalias install sync ip net red service shutdown reboot help 2>/dev/null

# install: pacman/apt... لو وسائط تشبه coreutils install (مسارات أو -D -m -t -o)
__hl_is_real_install() {
    (($#)) || return 1
    local a
    for a in "$@"; do
        case $a in
            --mode*|--owner*|--group*|--target-directory*|--directory|--compare|--preserve-timestamps|--strip*|--backup*|--no-target-directory) return 0 ;;
            --*) ;;
            -[a-zA-Z]*[DmtTo]*|-C|-p) return 0 ;;
            */*) return 0 ;;
        esac
    done
    return 1
}
install() {
    if __hl_is_real_install "$@"; then command install "$@"; else helwan_install "$@"; fi
}

sync()     { if (($#)); then command sync "$@"; else helwan_sync; fi; }
ip()       { if (($#)); then command ip "$@"; else helwan_ip; fi; }
net()      { if (($#)) && type -P net >/dev/null; then command net "$@"; else helwan_net; fi; }
red()      { if (($#)) && type -P red >/dev/null; then command red "$@"; else helwan_net; fi; }
shutdown() { if (($#)); then command shutdown "$@"; else helwan_shutdown; fi; }
reboot()   { if (($#)); then command reboot "$@"; else helwan_reboot; fi; }
help()     { if (($#)); then builtin help "$@"; else helwan_help; fi; }

# service: يقبل الصيغتين  service restart nginx  و  service nginx restart
service() {
    local verbs=" start stop restart reload status enable disable is-active is-enabled try-restart reload-or-restart mask unmask "
    if (($# == 0)); then helwan_service; return; fi
    if [ "$1" = "--status-all" ]; then
        command service --status-all 2>/dev/null || systemctl list-units --type=service
    elif [[ $1 != -* && $verbs != *" $1 "* && $verbs == *" ${2:-} "* ]]; then
        helwan_service "$2" "$1" "${@:3}"
    else
        helwan_service "$@"
    fi
}
