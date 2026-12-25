# games2.sh <id>... : in the container, one game after another, each into /i/content/<id>
for id in "$@"; do
  case $id in ghm) n="Guitar Hero - Metallica";; ghvh) n="Guitar Hero - Van Halen";; ghsh) n="Guitar Hero - Smash Hits";; gh5) n="Guitar Hero 5";; ghwt) n="Guitar Hero World Tour";; gha) n="Guitar Hero - Aerosmith";; gh3) n="Guitar Hero III";; esac
  f=$(find /x -mindepth 2 -maxdepth 2 -path "/x/$n*" -name "*.iso" | head -1); mkdir -p /i/content/$id
  /i/out/ghwor-import game $id "$f" /a /i/content/$id > /i/content/$id.log 2>&1
  grep RESULT /i/content/$id.log || tail -1 /i/content/$id.log; du -sh /i/content/$id
done
