# run.sh <container name> <cpus> <arguments of ghwor-import, in the container's paths>: /x the ROMs, /i this folder, /a the game's assets
N=$1; C=$2; shift 2
W=/share/SSD_Downloads/ghwor-ps5
exec /share/CACHEDEV3_DATA/.qpkg/container-station/bin/docker run --rm --name "$N" --cpus "$C" --memory 10g -v /share/Media/ROMs/roms/xbox360:/x:ro -v $W/src/game/assets:/a:ro -v $W/import:/i ghwor-ps5-port:1 "$@"
