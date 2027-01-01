#!/bin/bash
# send_photos.sh ROBOT_ADDRESS FOLDER: puts the folder's .jpg files (600x450, plain JPEG) into the robot's album over home WiFi.
# It starts at photo 1, so it replaces photos that are already there.
[ -d "$2" ] || { echo "use: send_photos.sh ROBOT_ADDRESS FOLDER"; exit 2; }
n=0
for f in "$2"/*.jpg; do
  n=$((n + 1)); ok=0
  for t in 1 2 3 4 5 6; do
    r=$(curl -s -m 15 -F "n=$n" -F "f=@$f;type=image/jpeg" "http://$1/api/album")
    if echo "$r" | grep -q '"album":'; then ok=1; break; fi
    echo "photo $n, try $t: ${r:-no answer}"; sleep 1
  done
  [ $ok = 1 ] || { echo "stopped at photo $n"; exit 1; }
done
echo "sent $n"
