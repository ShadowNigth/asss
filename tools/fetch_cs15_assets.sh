#!/usr/bin/env bash
# Fetches the official Counter-Strike 1.5 (cs15_retail) branch from Ch0wW/counterstrike-betas
# into assets/cs15_retail so you can load real GoldSrc .bsp maps, .wad textures, and .mdl models
# directly in the C++17 standalone engine!
set -euo pipefail

DEST="${1:-assets/cs15_retail}"
BRANCH="${2:-cs15_retail}"

if [ -d "$DEST/.git" ]; then
    echo "Updating existing checkout in $DEST (branch $BRANCH)..."
    git -C "$DEST" pull --ff-only
else
    echo "Cloning Counter-Strike branch '$BRANCH' into $DEST..."
    mkdir -p "$(dirname "$DEST")"
    git clone --depth 1 --single-branch --branch "$BRANCH" \
        https://github.com/Ch0wW/counterstrike-betas.git "$DEST"
fi

echo ""
echo "Done! You can now inspect or launch any real CS 1.5 GoldSrc map, e.g.:"
echo "  ./build/cs15_engine --inspect-bsp $DEST/cstrike/maps/de_dust2.bsp"
echo "  ./build/cs15_engine --web --port 8080 --gamedir $DEST/cstrike --map $DEST/cstrike/maps/de_dust2.bsp"
