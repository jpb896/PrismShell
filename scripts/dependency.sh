#!/bin/bash
# Fetch one of the repositories in scripts/dependencies.txt into .local/dependencies.
#   scripts/dependency.sh NAME            fetches it if needed, and prints its folder
#   scripts/dependency.sh --commit NAME   prints its commit, without fetching
#   scripts/dependency.sh --changes NAME  prints how many commits it has on top of GTK's release
#   WIN4WINE_DEPENDENCIES=DIR   use DIR/NAME as it is, for work on them
# The commit's hash covers all its files, so git refuses anything else.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
what=folder
case ${1:-} in --commit | --changes) what=${1#--}; shift ;; esac
name=${1:?NAME}
read -r commit changes url < <(awk -v n="$name" '$1 == n { print $2, $3, $4 }' "$root/scripts/dependencies.txt") ||
    { printf 'No dependency %s in scripts/dependencies.txt\n' "$name" >&2; exit 1; }
unset GIT_DIR GIT_WORK_TREE GIT_INDEX_FILE
own=${WIN4WINE_DEPENDENCIES:+$WIN4WINE_DEPENDENCIES/$name}
if [[ $what == changes ]]; then
    printf '%s\n' "$changes"
    exit
elif [[ -n $own && -d $own ]]; then
    if [[ $what == commit ]]; then git -C "$own" rev-parse HEAD; else printf '%s\n' "$own"; fi
    exit
elif [[ $what == commit ]]; then
    printf '%s\n' "$commit"
    exit
fi
folder=$root/.local/dependencies/$name
if [[ -d $folder/.git && $(git -C "$folder" rev-parse HEAD 2>/dev/null) == "$commit" &&
    -z $(git -C "$folder" status --porcelain 2>/dev/null) ]]; then
    printf '%s\n' "$folder"
    exit
fi
command -v git >/dev/null || { printf 'Fetching %s needs git\n' "$name" >&2; exit 1; }
printf 'Fetching %s (%s)\n' "$name" "${commit:0:10}" >&2
new=$folder.new
rm -rf -- "${new:?}"
mkdir -p "$new"
git init -q "$new"
for try in 1 2 3; do
    ! git -C "$new" fetch -q --no-tags --depth $((changes + 1)) "$url" "$commit" || break
    ((try < 3)) || { printf '%s could not be fetched from %s\n' "$name" "$url" >&2; exit 1; }
    sleep 2
done
git -C "$new" -c advice.detachedHead=false checkout -q --detach "$commit"
rm -rf -- "${folder:?}"
mv -- "$new" "$folder"
printf '%s\n' "$folder"
