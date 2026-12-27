#!/bin/sh
# Puts the game next to this script into the applications menu, for this user only.
# "install.sh remove" takes it out again, and leaves the scores alone.
set -eu
data="${XDG_DATA_HOME:-$HOME/.local/share}"
game="$data/pac-man-blood/game"
entry="$data/applications/pac-man.desktop"
command="$HOME/.local/bin/pac-man"

from="$(cd "$(dirname "$0")" && pwd -P)"

if [ "${1:-}" = remove ]; then
    rm -rf "$game"
    rm -f "$entry" "$command"
    echo "Removed. The scores are still in $data/pac-man-blood."
    exit
fi
if [ -d "$game" ] && [ "$from" = "$(cd "$game" && pwd -P)" ]; then
    echo "This is the installed game. To update it, run install.sh from the new folder." >&2
    exit 1
fi

rm -rf "$game"
mkdir -p "$game" "$data/applications" "$HOME/.local/bin"
cp -r "$from/pac-man" "$from/assets.bin" "$from/icon.png" "$from/data" "$from/sounds" "$from/install.sh" "$game/"
ln -sf "$game/pac-man" "$command"
cat > "$entry" <<END
[Desktop Entry]
Type=Application
Name=!? PAC MAN ?!
GenericName=Pac-Man
Comment=Eat the dots, mind the ghosts
Exec="$game/pac-man"
Icon=$game/icon.png
Categories=Game;ArcadeGame;
StartupWMClass=pac-man
END
echo "Installed. It is in the applications menu as \"!? PAC MAN ?!\", and starts with: pac-man"
