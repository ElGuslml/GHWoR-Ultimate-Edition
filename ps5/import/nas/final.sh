# final.sh: every game of content/ joined into final/userdata, the songs, then the DLC list and its index over all of them
W=/share/SSD_Downloads/ghwor-ps5/import; D=/share/CACHEDEV3_DATA/.qpkg/container-station/bin/docker
$D run --rm --name ghwor-import-final --cpus 3 --memory 8g -v $W/../src/game/assets:/a:ro -v $W:/i -v $W/songs:/app0/songs:ro -v $W/dlc/all:/app0/dlc:ro ghwor-ps5-port:1 bash -c "
set -e; mkdir -p /i/final/userdata/Mods; cd /i/content
for g in ghwt ghm ghvh ghsh gh5 gha gh3; do [ -d \$g/userdata ] && cp -rl --remove-destination \$g/userdata /i/final/; done
rm -f /i/final/userdata/Mods/enabled.txt; ls /i/final/userdata/Mods | grep ^imported- > /tmp/e; cp /tmp/e /i/final/userdata/Mods/enabled.txt; cat /tmp/e
/i/out/ghwor-import songs /app0/songs -- /i/final
/i/out/ghwor-import dlc /app0/dlc /a /i/final /app0/dlc | grep -v \"^dlc: off\"
ls /i/final/userdata/0000000000000000/41560883/00000002; du -sh /i/final /app0/dlc"
