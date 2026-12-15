# Shared by the headless test and the editor on CachyOS.
# Call from the prototype directory with an absolute runtime root.
root=${LO_ROOT:-"$PWD/../.build/runtime"}
if [[ -z ${LO_ROOT:-} && ! -d $root ]]; then root=/; fi
root=$(realpath "$root")
if [[ ! -d "$root/usr/lib/libreoffice/program" ]]; then
    echo "Brak biblioteki LibreOffice. Wskaż LO_ROOT albo uruchom ./prototype/prepare.sh." >&2
    exit 2
fi

# Dependencies already installed on the host may be absent from the unpacked tree.
share=()
for name in liblangtag libexttextcat; do
    path=/usr/share/$name
    [[ ! -d "$root$path" ]] || path=$root$path
    share+=(--ro-bind "$path" "/usr/share/$name")
done

sandbox=(bwrap --unshare-all --die-with-parent --clearenv
    --ro-bind /usr/bin /usr/bin --ro-bind /usr/lib /usr/lib
    --symlink usr/lib /lib --symlink usr/lib /lib64 --symlink usr/bin /bin
    --ro-bind /etc/fonts /etc/fonts --ro-bind /usr/share/fonts /usr/share/fonts
    --ro-bind /usr/share/fontconfig /usr/share/fontconfig
    --ro-bind-try /usr/share/poppler /usr/share/poppler
    --ro-bind-try /var/cache/fontconfig /var/cache/fontconfig
    --ro-bind "$root/usr/lib" /runtime --ro-bind "$root/etc/libreoffice" /etc/libreoffice
    "${share[@]}" --setenv LD_LIBRARY_PATH /runtime --setenv LANG C.UTF-8
    --setenv HOME /tmp --setenv PATH /usr/bin --setenv SAL_USE_VCLPLUGIN svp
    --tmpfs /tmp --dev /dev --proc /proc)
