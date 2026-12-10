![Arduino](https://img.shields.io/badge/Arduino-008184.svg?logo=arduino)
![Arduino IDE 1.8.19](https://img.shields.io/badge/IDE%20Arduino-1.8.19-00878F)
![ESP32](https://img.shields.io/badge/ESP32-e7352c.svg?logo=espressif&logoColor=fff)
![LilyGO TTGO T-Display](https://img.shields.io/badge/LilyGO%20TTGO%20T%20Display-E67E22)
![PCM5102A](https://img.shields.io/badge/PCM5102A-FFFF00)
![MIT License](https://img.shields.io/badge/MIT%20License-FFFFFF)

# 📻 Web Radio TTGO T-Display

Une radio Internet autonome : une carte **LilyGO TTGO T-Display** (ESP32 + écran couleur) reçoit les radios françaises par WiFi, un petit module **PCM5102A** les transforme en son de qualité sur une prise jack, et une **télécommande infrarouge** permet de tout piloter depuis le canapé. Une batterie LiPo la rend portable, et elle se recharge par l'USB-C.

![Montage final](images/montage_final.jpg)

*Version 1 : février 2022 — Version 2 (remise à jour complète) : décembre 2026.*    
*Ce montage fait partie de mes premiers projets, je le conserve ici pour garder une trace du code et du câblage.*

---

## Sommaire

- [Fonctions](#fonctions)
- [Matériel](#matériel)
- [Câblage](#câblage)
- [Le module audio PCM5102A : à lire absolument](#le-module-audio-pcm5102a--à-lire-absolument)
- [Batterie et recharge](#batterie-et-recharge)
- [Installation du logiciel](#installation-du-logiciel)
- [Utilisation](#utilisation)
- [Les stations](#les-stations)
- [Dépannage](#dépannage)
- [Contenu du dépôt](#contenu-du-dépôt)
- [Pour aller plus loin](#pour-aller-plus-loin)
- [Remerciements](#remerciements)

---

## Fonctions

- **18 radios françaises** (Radio France, RTL, NRJ, Europe…), accès direct par les touches 0 à 9 ou défilement ⏮ / ⏭.
- **Son numérique** via un convertisseur PCM5102A (sortie jack 3,5 mm, à brancher sur une enceinte amplifiée ou un casque).
- **Titre du morceau** affiché sous le nom de la station (quand la radio le transmet).
- **Trois écrans** : radio, horloge (heure d'été/hiver automatique) et tension de la batterie.
- **Volume** de 0 à 21, touche maintenue = réglage continu, et touche muet.
- **Mémoire** : la dernière station et le dernier volume sont repris au démarrage.
- **Robuste** : message clair si le WiFi manque ou si une station ne répond pas, reconnexion automatique.
- **Portable** : batterie LiPo, rechargée par l'USB-C de la carte.

---

## Matériel

| Qté | Composant                                                                   | Remarques                                                                 |
| --- | --------------------------------------------------------------------------- | ------------------------------------------------------------------------- |
| 1   | **LilyGO TTGO T-Display V1.1**                                              | ESP32, écran IPS 1,14" 240 × 135, puce USB CH9102F, **sans PSRAM**        |
| 1   | **Module PCM5102A** (DAC I2S)                                               | version avec broches VIN, GND, LCK, DIN, BCK, SCK + jack (noir ou violet) |
| 1   | **Récepteur IR VS1838B**                                                    | 38 kHz                                                                    |
| 1   | **Télécommande NEC 21 touches**                                             | pile CR2032                                                               |
| 1   | **Batterie LiPo 3,7 V** avec circuit de protection                          | ici 3 700 mAh (LP103395) ; une plus petite convient mieux                 |
| 1   | **Câble JST-GH 1,25 mm 2 broches**                                          | fourni avec la T-Display                                                  |
| 1   | **Interrupteur à glissière** 3 broches                                      | marche / arrêt                                                            |
| 1   | **Plaque à trous** double face 6 × 8 cm, pas de 2,54 mm                     |                                                                           |
| —   | Barrettes femelles 2,54 mm, fil de câblage, entretoises M3, support en bois |                                                                           |

📄 Fiche officielle de la carte : <https://wiki.lilygo.cc/products/t-display-series/t-display/>

---

## Câblage

![Schéma](schema/schema_web_radio.png)

| T-Display                        | →   | Composant                                        | Rôle                          |
| -------------------------------- | --- | ------------------------------------------------ | ----------------------------- |
| **GPIO 27**                      | →   | PCM5102A **BCK**                                 | horloge des bits (I2S)        |
| **GPIO 26**                      | →   | PCM5102A **LCK** (LRCK)                          | horloge gauche/droite (I2S)   |
| **GPIO 25**                      | →   | PCM5102A **DIN**                                 | données audio (I2S)           |
| **3V3**                          | →   | PCM5102A **VIN**                                 | alimentation du module        |
| **GND**                          | →   | PCM5102A **GND**                                 | masse                         |
| —                                |     | PCM5102A **SCK** → **GND** du module             | ⚠️ obligatoire, voir plus bas |
| **GPIO 2**                       | →   | VS1838B **OUT**                                  | signal de la télécommande     |
| **3V3**                          | →   | VS1838B **VCC**                                  | alimentation                  |
| **GND**                          | →   | VS1838B **GND**                                  | masse                         |
| connecteur **batterie** (au dos) | ←   | LiPo **+** via l'interrupteur, LiPo **−** direct | alimentation portable         |

> 💡 Toutes les masses (GND) sont communes. Les deux broches 3V3 et toutes les broches GND de la T-Display sont reliées entre elles à l'intérieur de la carte.

Le guide pas à pas, avec photos, mesures de contrôle et ordre des soudures, est dans **[docs/MONTAGE.md](docs/MONTAGE.md)**.

---

## Le module audio PCM5102A : à lire absolument

Sur le schéma figure la mention :

> *FLT, DEMP, XSMT et FMT, réglés par les ponts du module : 1, 2, 4 = L ; 3 = H (XSMT)*

Voici ce qu'elle veut dire, en clair.

La puce PCM5102A a quatre **broches de réglage**. Chacune se règle en la reliant soit à la masse (**L** = *Low*, niveau bas, 0 V), soit au 3,3 V (**H** = *High*, niveau haut). Sur le module, ces quatre réglages sont faits par **de petits ponts de soudure au dos de la carte, marqués H1L, H2L, H3L et H4L**. Les broches correspondantes sont repérées **1 à 4** sur la face et **FLT, DEMP, XSMT, FMT** au dos. Il n'y a donc **aucun fil à brancher** dessus, d'où les croix (« non connecté ») sur le schéma. La correspondance complète des broches, face et dos, est dans [docs/MONTAGE.md](docs/MONTAGE.md#42-les-broches-du-module-face-et-dos).

| Pont | Broche   | Ce qu'elle règle                                          | L (bas)          | H (haut)                | Réglage               |
| ---- | -------- | --------------------------------------------------------- | ---------------- | ----------------------- | --------------------- |
| 1    | **FLT**  | type de filtre numérique                                  | filtre normal    | filtre à faible latence | **L**                 |
| 2    | **DEMP** | désaccentuation (vieux enregistrements « pré-accentués ») | désactivée       | activée                 | **L**                 |
| 3    | **XSMT** | **muet**                                                  | 🔇 **muet**      | 🔊 **son actif**        | **H** ← indispensable |
| 4    | **FMT**  | format des données                                        | **I2S** standard | justifié à gauche       | **L**                 |

Ces réglages sont normalement faits **d'usine**. Le piège classique est **XSMT** : s'il est sur L, le module reste muet en permanence. On le vérifie au multimètre : environ **3,3 V** sur la broche 3.

### Et la broche SCK ?

C'est **le** piège de ce module. SCK est l'entrée d'une horloge système. L'ESP32 ne la fournit pas ici. Quand **SCK est reliée à la masse**, la puce comprend qu'elle doit fabriquer cette horloge elle-même (grâce à une PLL interne, à partir de BCK). **Si SCK reste « en l'air »**, le module peut rester totalement silencieux, alors que tout le reste est bon.

➡️ Soudez le **petit pont à deux pastilles à côté de l'inscription « SCK »**, ou reliez la broche SCK à GND par un fil. Vérifiez en continuité : SCK–GND doit biper.

---

## Batterie et recharge

- La batterie se branche sur le **connecteur JST-GH 1,25 mm au dos de la T-Display**, avec le câble fourni.
- La T-Display a un **chargeur LiPo intégré** : dès que l'USB-C est branché, elle alimente la radio **et** recharge la batterie.
- L'interrupteur est placé sur le **fil +** de la batterie (on coupe l'alimentation, jamais la masse). Conséquence : **la batterie ne se recharge que si l'interrupteur est sur marche**.
- La touche **Mode** de la télécommande affiche la tension : « Sur USB » quand le câble est branché, sinon la tension réelle et un pourcentage approximatif (3,3 V = vide, 4,2 V = pleine).
- Avec 3 700 mAh, l'autonomie est confortable (de l'ordre d'une journée d'écoute, estimation non mesurée). La recharge complète par la petite carte prend en revanche plusieurs heures.

> ⚠️ **Avant le premier branchement**, vérifiez la polarité au multimètre : le fil qui arrive sur le **+** marqué près du connecteur de la carte doit être à **+3,7 V** environ. Une inversion peut détruire le chargeur.

---

## Installation du logiciel

Le programme utilise volontairement des **versions précises** des outils. Les versions plus récentes ne fonctionnent pas avec cette carte (voir [Dépannage](#dépannage)).

| Élément                           | Version                                | Pourquoi                                                                                |
| --------------------------------- | -------------------------------------- | --------------------------------------------------------------------------------------- |
| Arduino IDE                       | 1.8.19 (2.x fonctionne aussi)          |                                                                                         |
| **Core ESP32** (Espressif)        | **2.0.17**                             | les cores 3.x et 4.x ont supprimé l'ancien pilote I2S utilisé par la bibliothèque audio |
| **ESP32-audioI2S** (schreibfaul1) | **série 2.0.x** (ici la release 2.0.6) | les versions 3.x demandent un core récent et de la PSRAM, absente de la T-Display       |
| **IRremote**                      | **2.6.1**                              | le programme utilise l'ancienne interface `decode(&results)`                            |
| **TFT_eSPI** (Bodmer)             | 2.5.x                                  |                                                                                         |
| Preferences, WiFi                 | fournies avec le core                  |                                                                                         |

### Étapes

1. **Core ESP32** : *Fichier > Préférences > URL de gestionnaire de cartes*, ajoutez
   `https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json`
   puis *Outils > Type de carte > Gestionnaire de carte* → « esp32 » → version **2.0.17**.

2. **Bibliothèques** :
   
   - IRremote **2.6.1** et TFT_eSPI par le gestionnaire de bibliothèques ;
   - ESP32-audioI2S : téléchargez le ZIP d'une release **2.0.x** sur <https://github.com/schreibfaul1/ESP32-audioI2S/releases>, puis *Croquis > Inclure une bibliothèque > Ajouter la bibliothèque .ZIP*.

3. **Configurer l'écran** : dans `Arduino/libraries/TFT_eSPI/User_Setup_Select.h`, commentez `#include <User_Setup.h>` et décommentez `#include <User_Setups/Setup25_TTGO_T_Display.h>`. Sans cela, l'écran reste noir.

4. **Vos identifiants WiFi** : copiez `secrets_exemple.h` en **`secrets.h`** dans le dossier `Web_Radio_TTGO_v2/` et remplissez-le. Ce fichier n'est jamais publié (voir `.gitignore`).

5. **Réglages** du menu *Outils* :
   
   | Réglage          | Valeur                                                        |
   | ---------------- | ------------------------------------------------------------- |
   | Type de carte    | ESP32 Dev Module                                              |
   | Partition Scheme | Default 4MB with spiffs (ou *Huge APP* si « Sketch too big ») |
   | PSRAM            | Disabled                                                      |
   | Upload Speed     | 921600 (115200 en cas d'échec)                                |
   | Port             | `/dev/ttyACM0` sous Linux (puce CH9102F), `COMx` sous Windows |

6. Ouvrez `Web_Radio_TTGO_v2/Web_Radio_TTGO_v2.ino` et téléversez.

### Particularités Linux

```bash
sudo apt install python3-serial      # module "serial" demandé par esptool (core 2.0.17)
sudo usermod -aG dialout $USER       # accès au port série (se déconnecter / reconnecter)
sudo apt remove brltty               # si la carte n'apparaît pas : ce service capture les puces CH9102/CH340
```

---

## Utilisation

| Touche              | Action                                                              |
| ------------------- | ------------------------------------------------------------------- |
| **0 à 9**           | accès direct aux stations 0 à 9                                     |
| **⏮ / ⏭**           | station précédente / suivante (boucle de la dernière à la première) |
| **VOL− / VOL+**     | volume −1 / +1 (maintenir pour un réglage continu)                  |
| **EQ / RPT / U/SD** | volume direct : 6 / 10 / 15                                         |
| **🔇**              | muet / reprise                                                      |
| **⏯**               | écran **horloge** ↔ radio                                           |
| **Mode**            | écran **batterie** ↔ radio                                          |
| **⏻**               | éteint / rallume l'écran (n'importe quelle touche le rallume)       |

Au démarrage, la radio se connecte au WiFi puis reprend **la dernière station écoutée** au dernier volume.

---

## Les stations

| N°  | Station        |     | N°  | Station         |
| --- | -------------- | --- | --- | --------------- |
| 0   | RTL 2          |     | 9   | ICI Poitou      |
| 1   | France Info    |     | 10  | Nostalgie       |
| 2   | France Musique |     | 11  | Skyrock         |
| 3   | France Inter   |     | 12  | RMC             |
| 4   | RTL            |     | 13  | Radio Classique |
| 5   | France Culture |     | 14  | Fun Radio       |
| 6   | Europe 1       |     | 15  | Europe 2        |
| 7   | FIP            |     | 16  | Chérie FM       |
| 8   | Jazz Radio     |     | 17  | NRJ             |

Les adresses des flux **changent de temps en temps** (entre 2022 et 2026, sept stations sur dix-huit ont changé). Pour les vérifier depuis un PC Linux :

```bash
bash outils/tester_stations.sh
```

Chaque ligne doit afficher **`200 audio/mpeg`**. Attention : un `200` avec `application/json` ou `text/html` signifie que le serveur répond, **mais pas avec du son**.

Pour trouver une nouvelle adresse (exemple avec Nostalgie) :

```bash
curl -s "https://de1.api.radio-browser.info/json/stations/search?name=nostalgie&countrycode=FR&codec=MP3&hidebroken=true&order=votes&reverse=true&limit=8" \
| python3 -c "import sys,json; [print(s['name'],'|',s['url_resolved']) for s in json.load(sys.stdin)]"
```

Puis remplacez l'adresse dans le tableau `stations[]` du programme. Privilégiez les flux **MP3**. Pour ajouter une station, ajoutez une ligne au tableau : tout le reste s'adapte (nom de **13 caractères maximum** pour tenir sur une ligne de l'écran).

---

## Dépannage

Problèmes réellement rencontrés lors de la remise en route de 2026 :

| Symptôme                                                        | Cause                                                               | Solution                                                                                                                     |
| --------------------------------------------------------------- | ------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------- |
| `fatal error: driver/i2s.h: No such file`                       | core ESP32 3.x ou 4.x                                               | revenir au core **2.0.17**                                                                                                   |
| erreurs `i2s_new_channel`, `I2S_STD_…`                          | bibliothèque audio 3.x                                              | installer une release **2.0.x**                                                                                              |
| `No module named 'serial'`                                      | pyserial absent (Linux)                                             | `sudo apt install python3-serial`                                                                                            |
| `Failed to connect… No serial data received` sur `/dev/ttyS0`   | mauvais port                                                        | choisir `/dev/ttyACM0`                                                                                                       |
| écran noir après téléversement                                  | TFT_eSPI non configurée                                             | sélectionner `Setup25_TTGO_T_Display.h`                                                                                      |
| télécommande : codes `3D9AE3F7 -> inconnu`                      | décodage NEC raté, IRremote renvoie une « empreinte »               | déjà géré par `normaliseCode()` dans le programme                                                                            |
| écran figé, télécommande sans effet                             | ancien programme bloqué sur le WiFi                                 | corrigé dans la v2 (attente limitée à 20 s)                                                                                  |
| `404 Not Found` ou `ContentType application/json not supported` | adresse de flux obsolète                                            | voir [Les stations](#les-stations)                                                                                           |
| **aucun son**, alors que le flux est décodé                     | **SCK non reliée à GND**, XSMT à L, ou module PCM5102A hors service | voir [le module PCM5102A](#le-module-audio-pcm5102a--à-lire-absolument) et les mesures de [docs/MONTAGE.md](docs/MONTAGE.md) |

---

## Contenu du dépôt

```
web-radio-ttgo/
├── README.md                  ← ce fichier
├── Web_Radio_TTGO_v2/
│   └── Web_Radio_TTGO_v2.ino  ← le programme
├── secrets_exemple.h          ← modèle pour vos identifiants WiFi
├── .gitignore                 ← empêche de publier secrets.h
├── docs/
│   ├── MONTAGE.md             ← montage pas à pas et mesures de contrôle
│   └── CODE.md                ← le programme expliqué section par section
├── schema/
│   └── schema_web_radio.png   ← schéma électrique (EasyEDA)
├── images/                    ← photos du montage
├── variantes/
│   └── Web_Radio_D32_LCD/     ← variante LOLIN D32 PRO + LCD 2004 (testée)
│   └── Web_Radio_D32_TFT/     ← variante LOLIN D32 PRO + TFT 2.4 + batterie (testée)
└── outils/
    ├── tester_stations.sh     ← vérifie que les flux répondent
    └── test_son_PCM5102A/     ← programme de test du module audio (bip 440 Hz)
```

---

## Pour aller plus loin

Le fonctionnement du programme est expliqué en détail, pour débutants, dans **[docs/CODE.md](docs/CODE.md)** : structure, boucle non bloquante, télécommande, affichage, sauvegarde en mémoire flash, heure d'été…

Idées d'évolution : défilement des titres trop longs, réveil-matin, réglage du WiFi sans recompiler (portail de configuration), mise en veille automatique sur batterie.

---

## Remerciements

- [ESP32-audioI2S](https://github.com/schreibfaul1/ESP32-audioI2S) de Wolle (schreibfaul1) : lecture des flux et décodage MP3.
- [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) de Bodmer : pilote de l'écran.
- [Arduino-IRremote](https://github.com/Arduino-IRremote/Arduino-IRremote) : réception infrarouge.
- [radio-browser.info](https://www.radio-browser.info/) : annuaire libre des radios.
- LilyGO pour la documentation de la T-Display.

