#!/bin/bash
# Vérifie que les flux de la web radio répondent (Linux, depuis le PC).
# Usage : bash outils/tester_stations.sh
#   200 audio/mpeg               -> OK pour la radio (MP3)
#   200 application/json, text/html -> le serveur répond, mais PAS avec du son
#   404, 000...                  -> adresse à remplacer

while IFS='|' read -r num nom url; do
  res=$(curl -s -o /dev/null -L -m 6 -w "%{http_code} %{content_type}" "$url")
  case "$res" in
    "200 audio/mpeg"*) etat="OK" ;;
    *)                 etat="<-- A VERIFIER" ;;
  esac
  printf "%-3s %-14s %-28s %s\n" "$num" "$nom" "$res" "$etat"
done <<'LISTE'
0|RTL 2|https://streaming-ice.audiomeans.fr/rtl/feed-rtl2-mp3-128
1|FRANCE INFO|http://icecast.radiofrance.fr/franceinfo-midfi.mp3
2|FR MUSIQUE|http://icecast.radiofrance.fr/francemusique-midfi.mp3
3|FRANCE INTER|http://icecast.radiofrance.fr/franceinter-midfi.mp3
4|RTL|https://streaming-ice.audiomeans.fr/rtl/feed-rtl-mp3-128
5|FR CULTURE|http://icecast.radiofrance.fr/franceculture-midfi.mp3
6|EUROPE 1|http://stream.europe1.fr/europe1.mp3
7|FIP|http://icecast.radiofrance.fr/fip-midfi.mp3
8|JAZZ RADIO|http://jazzradio.ice.infomaniak.ch/jazzradio-high.mp3
9|ICI POITOU|http://icecast.radiofrance.fr/fbpoitou-midfi.mp3
10|NOSTALGIE|https://streaming.nrjaudio.fm/oug7girb92oc?origine=tingfm
11|SKYROCK|http://icecast.skyrock.net/s/natio_mp3_128k
12|RMC|http://audio.bfmtv.com/rmcradio_128.mp3
13|R. CLASSIQUE|http://radioclassique.ice.infomaniak.ch/radioclassique-high.mp3
14|FUN RADIO|https://streaming-ice.audiomeans.fr/rtl/feed-funradio-mp3-128
15|EUROPE 2|http://europe2.lmn.fm/europe2.mp3
16|CHERIE FM|https://cdnradio.streamakaci.com/cheriefm1.mp3
17|NRJ|http://cdn.nrjaudio.fm/adwz2/fr/30001/mp3_128.mp3?origine=fluxradios
LISTE
