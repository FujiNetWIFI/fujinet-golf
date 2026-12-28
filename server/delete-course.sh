#!/bin/sh
# delete-course.sh [-y] [NUM...] -- deletes published courses from the
# editor's library, so that their numbers are given to the next courses
# published (the lowest free one first). Run as root on the editor's host:
#
#     sudo sh delete-course.sh                 lists the courses
#     sudo sh delete-course.sh 103 104         deletes these two, after asking
#     sudo sh delete-course.sh -y 103          without asking
#
# The course's edit link stops working. The rooms that follow the library
# drop it within a minute; a round being played on it finishes. The files are
# not erased but moved to deleted/ beside data/. The editor is stopped for
# the moment it takes. The built-in courses (under 100) cannot be deleted.
set -e
dir=${GOLF_DIR:-/srv/fujinet-golf}
unit=golf-editor

if [ "$(id -u)" != 0 ]; then
    echo "run it with sudo: sudo sh $0 [-y] [NUM...]" >&2
    exit 1
fi

# record NUM: the course's file
record() {
    grep -l "^{\"id\":\"[a-z0-9]*\",\"key\":\"[a-z0-9]*\",\"num\":$1," "$dir"/data/*.json 2>/dev/null | head -n 1
}

# describe FILE: its number, name, author, holes and date (never its key)
describe() {
    num=$(sed -n 's/^{"id":"[a-z0-9]*","key":"[a-z0-9]*","num":\([0-9]*\),.*/\1/p' "$1")
    name=$(sed -n 's/.*"published":{"name":"\([^"]*\)".*/\1/p' "$1")
    author=$(sed -n 's/.*"published":{[^[]*"author":"\([^"]*\)".*/\1/p' "$1")
    holes=$(sed 's/.*"published"://' "$1" | grep -o '"par":' | wc -l)
    when=$(sed -n 's/.*"updated":"\([0-9-]*\)T.*/\1/p' "$1")
    hidden=
    if grep -q '^{[^{]*"hidden":true' "$1"; then hidden=" (hidden)"; fi
    printf '%5d  %-16s  %-8s  %2d holes  %s%s\n' "$num" "$name" "$author" "$holes" "$when" "$hidden"
}

ask=1
if [ "$1" = -y ]; then
    ask=
    shift
fi
if [ $# = 0 ]; then
    for file in "$dir"/data/*.json; do
        [ -f "$file" ] || continue
        if grep -q '^{[^{]*"num":[1-9]' "$file"; then describe "$file"; fi
    done | sort -n
    exit 0
fi

# every number is checked before anything is touched
files=
for num in "$@"; do
    case "$num" in
    '' | *[!0-9]* | 0*)
        echo "not a course's number: $num" >&2
        exit 2
        ;;
    esac
    file=$(record "$num")
    if [ -z "$file" ]; then
        echo "there is no course $num to delete: nothing done" >&2
        exit 1
    fi
    case " $files " in
    *" $file "*) continue ;;
    esac
    files="$files $file"
    describe "$file"
done
if [ -n "$ask" ]; then
    printf 'Delete? [y/N] '
    read -r answer || answer=
    case "$answer" in
    y | Y | yes) ;;
    *)
        echo "nothing done"
        exit 1
        ;;
    esac
fi

mkdir -p "$dir/deleted"
chown --reference="$dir/data" "$dir/deleted"
chmod 700 "$dir/deleted" # (the files hold the courses' keys)
trap 'systemctl start $unit' EXIT
systemctl stop $unit
stamp=$(date -u +%Y%m%d-%H%M%S)
for file in $files; do # (ids are letters and digits: no spaces)
    to=$dir/deleted/$stamp-$(basename "$file")
    mv "$file" "$to"
    echo "deleted; its file is now $to"
done
