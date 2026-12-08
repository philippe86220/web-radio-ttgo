# Le programme expliqué

Ce document parcourt `Web_Radio_TTGO_v2.ino` **dans l'ordre du fichier** et explique ce que fait chaque partie, puis pourquoi elle est écrite ainsi. Il s'adresse à quelqu'un qui connaît les bases de l'Arduino (`setup()`, `loop()`, variables, fonctions).

[← Retour au README](../README.md)

---

## Sommaire

1. [Vue d'ensemble](#1-vue-densemble)
2. [Les bibliothèques](#2-les-bibliothèques)
3. [Les broches](#3-les-broches)
4. [La liste des stations](#4-la-liste-des-stations)
5. [La télécommande](#5-la-télécommande)
6. [Les objets et l'état du programme](#6-les-objets-et-létat-du-programme)
7. [Les fonctions utilitaires](#7-les-fonctions-utilitaires)
8. [L'affichage](#8-laffichage)
9. [La radio : changer de station, régler le volume](#9-la-radio--changer-de-station-régler-le-volume)
10. [Le traitement des touches](#10-le-traitement-des-touches)
11. [setup() : le démarrage](#11-setup--le-démarrage)
12. [loop() : la boucle principale](#12-loop--la-boucle-principale)
13. [Les fonctions appelées par la bibliothèque audio](#13-les-fonctions-appelées-par-la-bibliothèque-audio)
14. [Modifier le programme](#14-modifier-le-programme)

---

## 1. Vue d'ensemble

Le programme repose sur une idée importante : **ne jamais bloquer `loop()`**.

La bibliothèque audio doit recevoir la main **des centaines de fois par seconde** (par `audio.loop()`) pour télécharger le flux, le décoder et nourrir le DAC. Si le programme s'arrête, même une demi-seconde avec un `delay(500)`, le son se coupe.

Toute la radio est donc organisée comme une suite de petites vérifications rapides, répétées sans fin :

```
loop() ──► faire avancer l'audio
       ──► une touche reçue ?          → la traiter
       ──► le WiFi vient d'arriver ?   → lancer la station
       ──► le WiFi vient de partir ?   → l'afficher
       ──► station muette depuis 12 s ?→ afficher « indisponible »
       ──► flux coupé ?                → se reconnecter
       ──► nouveau titre ?             → l'afficher
       ──► une seconde écoulée ?       → rafraîchir l'horloge / la batterie
       ──► réglages à sauvegarder ?    → les écrire en mémoire
       ──► (et on recommence)
```

Pour mesurer le temps sans bloquer, on utilise `millis()`, qui donne le nombre de millisecondes depuis le démarrage. Au lieu d'« attendre une seconde », on se demande à chaque tour : « est-ce que une seconde s'est écoulée depuis la dernière fois ? ».

---

## 2. Les bibliothèques

```cpp
#include <Arduino.h>      // fonctions de base Arduino
#include <WiFi.h>         // connexion WiFi de l'ESP32
#include <Preferences.h>  // sauvegarde de valeurs en mémoire flash
#include <TFT_eSPI.h>     // pilote de l'écran couleur
#include "IRremote.h"     // réception de la télécommande infrarouge
#include "Audio.h"        // lecture des flux radio, décodage MP3, sortie I2S
#include "time.h"         // gestion de l'heure (NTP, fuseau horaire)
#include "secrets.h"      // VOS identifiants WiFi (non publiés)
```

Les chevrons `< >` cherchent un fichier dans les bibliothèques installées, les guillemets `" "` le cherchent d'abord **dans le dossier du croquis**. C'est pour cela que `secrets.h` est entre guillemets : il est à côté du `.ino`.

`secrets.h` contient seulement deux lignes :

```cpp
#define SECRET_SSID "nom_du_reseau"
#define SECRET_PASS "mot_de_passe"
```

Le garder dans un fichier séparé permet de publier le programme sur GitHub **sans y mettre son mot de passe WiFi**. Le fichier `.gitignore` empêche Git de l'envoyer.

---

## 3. Les broches

```cpp
#define PIN_IR      2    // sortie du récepteur VS1838B
#define I2S_DOUT   25    // PCM5102A DIN
#define I2S_BCLK   27    // PCM5102A BCK
#define I2S_LRC    26    // PCM5102A LCK
#define PIN_BATT   34    // tension batterie (pont diviseur /2 de la T-Display)
#define PIN_ADC_EN 14    // active le pont diviseur de mesure
```

`#define` crée un **nom** pour un nombre. Le compilateur remplace `PIN_IR` par `2` partout. Si un jour vous déplacez le récepteur IR sur une autre broche, il suffit de changer cette seule ligne.

Les broches 34 et 14 ne sont pas sur le connecteur : elles sont câblées **à l'intérieur** de la T-Display pour mesurer la batterie (voir § 7).

---

## 4. La liste des stations

```cpp
struct Station {
  const char *nom;
  const char *url;
};

constexpr Station stations[] = {
  {"RTL 2",         "https://streaming-ice.audiomeans.fr/rtl/feed-rtl2-mp3-128"},  // 0
  {"FRANCE INFO",   "http://icecast.radiofrance.fr/franceinfo-midfi.mp3"},         // 1
  // ...
};
constexpr uint8_t NB_STATIONS = sizeof(stations) / sizeof(stations[0]);

static_assert(NB_STATIONS >= 10,  "Il faut au moins 10 stations pour les touches 0 a 9");
static_assert(sizeof(stations) / sizeof(stations[0]) <= 255, "Trop de stations pour un uint8_t");
```

- Une **`struct`** regroupe plusieurs informations sous un même nom. Ici, une station a un **nom** (affiché à l'écran) et une **adresse** (l'URL du flux).
- `stations[]` est un **tableau** de ces structures. `stations[3].nom` vaut `"FRANCE INTER"`.
- `NB_STATIONS` est **calculé automatiquement** : la taille totale du tableau divisée par la taille d'un élément. Si vous ajoutez ou retirez une station, le reste du programme s'adapte tout seul.

### `const` ou `constexpr` ?

Les deux mots signifient « cette valeur ne changera pas », mais avec une nuance :

- avec **`const`**, le compilateur *peut* calculer la valeur à la compilation ;
- avec **`constexpr`**, il *doit* le faire, sinon il refuse de compiler.

Sur l'ESP32, un tableau constant comme celui-ci est de toute façon rangé dans la **mémoire flash**, pas en RAM : le programme produit est le même dans les deux cas. (Sur un Arduino Uno, au contraire, il faudrait ajouter `PROGMEM` pour éviter de copier les chaînes en RAM.) L'intérêt de `constexpr` est ailleurs : la valeur devient utilisable **par le compilateur lui-même**, par exemple dans un **`static_assert`**.

Un `static_assert` est une vérification faite **pendant la compilation**, qui ne coûte rien sur la carte. Si quelqu'un raccourcit la liste à moins de 10 stations, la compilation s'arrête avec le message indiqué, au lieu de laisser des touches de la télécommande sans effet. Le second contrôle s'assure que le nombre de stations tient dans un `uint8_t` (255 au maximum). Il porte sur le calcul `sizeof(...)` et non sur `NB_STATIONS`, qui aurait déjà été tronqué.

*Dans la version 1*, les noms et les adresses étaient dans **deux tableaux séparés**. Il fallait garder les deux dans le même ordre, ce qui est une source d'erreurs. Les regrouper évite ce problème.

Le nom fait **13 caractères au maximum**, car en taille de texte 3, l'écran de 240 pixels affiche 13 caractères de 18 pixels par ligne.

---

## 5. La télécommande

### 5.1. Les codes des touches

```cpp
constexpr uint32_t T_MARCHE = 0xFFA25D;  // écran allumé / éteint
constexpr uint32_t T_MUET   = 0xFFE21D;  // muet
// ...
constexpr uint32_t T_REPET  = 0xFFFFFFFF; // touche maintenue
```

Chaque touche envoie un code de 32 bits au format **NEC**, le protocole infrarouge le plus courant. Ils sont écrits en **hexadécimal** (`0x…`), la notation habituelle pour ce genre de valeur. `constexpr` déclare une constante connue dès la compilation, ce qui permet de l'utiliser dans un `switch`.

Quand on **maintient** une touche, la télécommande n'envoie pas le code de la touche en boucle, mais un code spécial de répétition, `0xFFFFFFFF`.

Les dix chiffres sont rangés dans un tableau, pour pouvoir les traiter avec une boucle (voir § 10) :

```cpp
constexpr uint32_t TOUCHES_CHIFFRES[10] = { 0xFF6897, 0xFF30CF, /* … */ 0xFF52AD };
```

### 5.2. Les « empreintes » : `normaliseCode()`

```cpp
uint32_t normaliseCode(uint32_t c) {
  switch (c) {
    case 0xE318261B: return T_MARCHE;
    case 0xA3C8EDDB: return T_VOLM;
    // ...
    default:         return c;
  }
}
```

C'est une particularité de ce projet. La bibliothèque IRremote 2.6.1 mesure la durée de chaque impulsion lumineuse. Avec le core ESP32 2.0.17, ces mesures sont parfois un peu décalées, et la bibliothèque **ne reconnaît plus le format NEC**. Dans ce cas, au lieu d'abandonner, elle calcule une **empreinte** (*hash*) : un nombre fabriqué à partir de la forme du signal. Il n'a rien à voir avec le code NEC, mais il est **toujours le même pour une même touche**.

`normaliseCode()` est une **table de traduction** : si on reçoit une empreinte connue, on la remplace par le vrai code NEC de la touche. Sinon (`default`), on renvoie le code tel quel. Le reste du programme ne manipule donc que des codes NEC, quelle que soit la façon dont la touche a été reçue.

---

## 6. Les objets et l'état du programme

```cpp
TFT_eSPI tft = TFT_eSPI();   // l'écran
IRrecv irrecv(PIN_IR);       // le récepteur infrarouge
decode_results results;      // la dernière touche reçue
Audio audio;                 // le lecteur de radio
Preferences prefs;           // la mémoire flash
```

Chaque bibliothèque fournit un **objet** qu'on crée une fois, puis qu'on utilise avec des appels comme `tft.print(...)` ou `audio.setVolume(...)`.

Viennent ensuite les **variables d'état**, la « mémoire de travail » du programme :

```cpp
enum Ecran { ECRAN_RADIO, ECRAN_HORLOGE, ECRAN_BATTERIE };
Ecran ecran = ECRAN_RADIO;   // écran actuellement affiché
```
> *(c'est une **machine à états** : chaque valeur de `ecran` est un état, et les touches `⏯` et `Mode` provoquent les transitions)*```


Un **`enum`** donne des noms lisibles à une liste de valeurs possibles. Écrire `ecran == ECRAN_HORLOGE` est plus clair que `ecran == 1`.

| Variable                            | Rôle                                                                                        |
| ----------------------------------- | ------------------------------------------------------------------------------------------- |
| `station`, `volume`, `muet`         | ce qu'on écoute et comment                                                                  |
| `ecranAllume`                       | rétroéclairage allumé ou éteint                                                             |
| `wifiOK`                            | le WiFi est connecté                                                                        |
| `fluxOK`                            | la station envoie du son décodable                                                          |
| `indispoAffiche`                    | le message « Station indisponible » est déjà affiché (pour ne pas le redessiner sans arrêt) |
| `debutConnexion`                    | moment (en ms) où l'on a demandé la station, pour savoir depuis combien de temps on attend  |
| `titre`, `titreChange`              | dernier titre reçu, et « il y a un nouveau titre à afficher »                               |
| `aSauver`, `tSauve`                 | « il faut sauvegarder », et depuis quand                                                    |
| `derniereTouche`, `tDerniereTouche` | pour gérer les touches maintenues                                                           |
| `tRafraich`                         | dernier rafraîchissement de l'horloge ou de la batterie                                     |

### Le fuseau horaire

```cpp
constexpr const char *TZ_FRANCE = "CET-1CEST,M3.5.0,M10.5.0/3";
```

Les deux mots-clés n'ont pas le même rôle : `const char` signifie que **le texte** ne peut pas être modifié ; `constexpr` rend **le pointeur lui-même** constant. Avec seulement `const char *TZ_FRANCE`, le texte serait protégé, mais le pointeur occuperait 4 octets de RAM et pourrait être redirigé vers un autre texte par erreur. C'est un piège courant en C++.

C'est la règle de l'heure française au format standard POSIX :

| Morceau     | Signification                                                                                                        |
| ----------- | -------------------------------------------------------------------------------------------------------------------- |
| `CET-1`     | heure d'hiver « CET », **UTC+1** (le signe est inversé dans cette notation)                                          |
| `CEST`      | nom de l'heure d'été (UTC+2, une heure de plus par défaut)                                                           |
| `M3.5.0`    | passage à l'heure d'été : **mois 3** (mars), **5ᵉ semaine** (= la dernière), jour **0** (dimanche), à 2 h par défaut |
| `M10.5.0/3` | retour à l'heure d'hiver : dernier dimanche d'**octobre**, à **3 h**                                                 |

*Dans la version 1*, le décalage était fixé à `+1` : l'horloge était juste en hiver, mais fausse d'une heure tout l'été.

---

## 7. Les fonctions utilitaires

### 7.1. `nettoieUTF8()` : enlever les accents

La police de l'écran ne contient que les caractères anglais. Or les titres envoyés par les radios sont codés en **UTF-8**, où une lettre accentuée occupe **deux octets** (par exemple « é » = `0xC3 0xA9`). Affichés tels quels, ils donneraient des symboles bizarres.

La fonction lit le texte octet par octet :

- octet inférieur à `0x80` : caractère ordinaire, on le recopie ;
- octet `0xC3` : c'est une lettre accentuée latine. On lit l'octet suivant et on le remplace par la lettre sans accent (`0xA9` → `e`) ;
- octet `0xE2` : il commence souvent un signe typographique sur trois octets (apostrophe courbe ’, guillemets), qu'on remplace par une apostrophe simple ;
- tout le reste est ignoré.

La taille de la destination (`taille`) est respectée pour ne jamais écrire en dehors du tableau.

### 7.2. `planifieSauvegarde()` : la sauvegarde différée

```cpp
void planifieSauvegarde() {
  aSauver = true;
  tSauve = millis();
}
```

Elle ne sauvegarde rien elle-même : elle note qu'**il faudra** sauvegarder, et à quel moment la demande a été faite. C'est `loop()` qui écrira en mémoire **5 secondes après la dernière modification** (§ 12).

*Pourquoi ?* La mémoire flash supporte un nombre limité d'effacements, de l'ordre de 100 000 par secteur. Si l'on tient VOL+ enfoncé, le volume change dix fois en deux secondes : on n'écrit qu'une seule fois, à la fin. La bibliothèque `Preferences` répartit aussi les écritures sur plusieurs secteurs, et la durée de vie se compte alors en siècles.

### 7.3. `tensionBatterie()`

```cpp
float tensionBatterie() {
  return analogReadMilliVolts(PIN_BATT) * 2 / 1000.0f;
}
```

L'entrée analogique de l'ESP32 ne supporte pas plus de 3,3 V environ, alors qu'une LiPo pleine fait 4,2 V. La T-Display contient donc un **pont diviseur** (deux résistances égales) qui divise la tension par 2 avant de l'envoyer sur le GPIO 34. On mesure en millivolts, on **multiplie par 2** pour retrouver la vraie tension, et on divise par 1000 pour l'avoir en volts.

Ce pont n'est actif que si le **GPIO 14 est à l'état haut** (fait dans `setup()`), ce qui évite qu'il vide la batterie quand on ne mesure pas.

Quand l'USB est branché, la mesure dépasse 4,35 V : l'écran affiche alors « Sur USB ».

### 7.4. `allumeEcran()`

Elle allume ou éteint le **rétroéclairage** (la broche `TFT_BL`, GPIO 4, définie par la configuration de TFT_eSPI). Le `#ifdef` protège la compilation si cette configuration n'est pas chargée.

---

## 8. L'affichage

L'écran mesure **240 × 135 pixels** en position paysage (`setRotation(3)`). Il est découpé en zones fixes :

```
 y = 0    ┌──────────────────────────────┐
          │ NOM DE LA STATION   (taille 3)│  rouge
 y = 32   │ VOLUME : 9          (taille 3)│  rouge
 y = 64   ├──────────────────────────────┤
          │ Titre du morceau en cours,    │  cyan (taille 2,
          │ jusqu'à 3 lignes de 20        │  20 caractères
          │ caractères                    │  par ligne)
 y = 135  └──────────────────────────────┘
```

Chaque fonction **efface seulement sa zone** (`fillRect`) avant d'écrire. Changer le volume ne redessine donc que la ligne du volume, sans clignotement de tout l'écran.

| Fonction                       | Rôle                                                                                                    |
| ------------------------------ | ------------------------------------------------------------------------------------------------------- |
| `afficheVolume()`              | ligne 2 : « VOLUME : n » ou « MUET »                                                                    |
| `afficheTitre(texte, couleur)` | zone du bas : titre du morceau, ou message d'état (orange pour les problèmes, gris pour « Connexion… ») |
| `afficheRadio()`               | écran radio complet ; choisit le bon message selon l'état (`wifiOK`, `indispoAffiche`, `titre`…)        |
| `afficheHorloge(complet)`      | heure en grand et date ; affiche « Synchro heure… » tant que l'heure n'a pas été reçue d'Internet       |
| `afficheBatterie(complet)`     | tension et pourcentage approximatif                                                                     |
| `redessine()`                  | appelle la bonne fonction selon l'écran actif                                                           |

Le paramètre **`complet`** sert à ne pas effacer tout l'écran à chaque seconde. Au premier affichage (`true`), on efface et on dessine le décor. Aux rafraîchissements suivants (`false`), on réécrit seulement les chiffres. `setTextColor(couleur, TFT_BLACK)` fait que chaque caractère efface son propre fond, ce qui évite le clignotement.

Pour l'horloge, `time(nullptr)` donne le nombre de secondes depuis le 1ᵉʳ janvier 1970. Tant qu'il est inférieur à 1 700 000 000 (novembre 2023), l'heure n'a pas encore été reçue. `localtime()` le convertit en date et heure françaises, grâce à la règle de fuseau, puis `strftime()` le met en forme (`%H:%M:%S`, `%d-%m-%Y`).

---

## 9. La radio : changer de station, régler le volume

### `changeStation(n)`

```cpp
void changeStation(uint8_t n) {
  station = n;
  ecran = ECRAN_RADIO;
  titre[0] = 0;              // efface l'ancien titre
  fluxOK = false;            // on attend que la nouvelle station réponde
  indispoAffiche = false;
  afficheRadio();
  if (wifiOK) audio.connecttohost(stations[n].url);
  debutConnexion = millis(); // départ du chronomètre de 12 s
  planifieSauvegarde();
}
```

Elle remet l'état à zéro, affiche le nouveau nom, demande à la bibliothèque audio de se connecter à l'URL, et **démarre un chronomètre**. Si la station n'a pas envoyé de son au bout de 12 secondes, `loop()` affichera « Station indisponible ».

`titre[0] = 0` met un caractère nul au début du tableau : pour le C, c'est une chaîne vide.

### `appliqueVolume()`

```cpp
audio.setVolume(muet ? 0 : volume);
```

La syntaxe `condition ? a : b` vaut `a` si la condition est vraie, sinon `b`. En mode muet, on envoie 0 à la bibliothèque **sans modifier la variable `volume`** : à la reprise, on retrouve le volume d'avant.

*Dans la version 1*, `volume` était un `byte` (de 0 à 255, sans valeur négative). À 0, un appui sur VOL− donnait… 255 ! Le test `if (volume < 0)` ne pouvait jamais être vrai. Maintenant, on vérifie **avant** de diminuer : `if (volume > 0) volume--;`.

---

## 10. Le traitement des touches

`traiteTouche(code)` reçoit un code NEC, déjà traduit par `normaliseCode()`.

**1. Touche maintenue**

```cpp
if (code == T_REPET) {
  if ((derniereTouche == T_VOLP || derniereTouche == T_VOLM) &&
      millis() - tDerniereTouche > 150) {
    code = derniereTouche;     // on rejoue VOL+ ou VOL−
  } else return;               // pour les autres touches, on ignore
}
```

Le code de répétition ne dit pas **quelle** touche est maintenue. On se souvient donc de la dernière. On ne répète que le volume (il serait gênant de zapper dix stations en maintenant ⏭), et au plus toutes les 150 ms pour que le réglage reste contrôlable.

**2. Rallumer l'écran** : n'importe quelle touche, sauf ⏻ elle-même, rallume l'écran s'il était éteint.

**3. Les chiffres**

```cpp
for (uint8_t k = 0; k < 10; k++) {
  if (code == TOUCHES_CHIFFRES[k]) {
    if (k < NB_STATIONS) changeStation(k);
    return;
  }
}
```

On cherche le code dans le tableau des chiffres : sa **position** `k` donne directement le numéro de la station. Dix lignes de la version 1 sont remplacées par cette boucle.

**4. Les autres touches**, par un `switch`. Notez le **modulo** (`%`) pour ⏮ et ⏭ :

```cpp
changeStation((station + 1) % NB_STATIONS);                 // suivante
changeStation((station + NB_STATIONS - 1) % NB_STATIONS);   // précédente
```

`%` donne le reste de la division. Après la station 17, `(17 + 1) % 18 = 0` : on revient à la première. Pour la précédente, on ajoute `NB_STATIONS` avant de retirer 1, pour ne jamais passer par un nombre négatif.

---

## 11. setup() : le démarrage

Exécutée une seule fois, dans cet ordre :

1. **Port série** à 115 200 bauds, pour les messages de diagnostic dans le moniteur série.

2. **Activation de la mesure de batterie** (GPIO 14 à l'état haut).

3. **Écran** : initialisation, rotation en paysage, fond noir.

4. **Lecture de la mémoire** :
   
   ```cpp
   prefs.begin("radio", false);              // espace de rangement nommé "radio"
   station = prefs.getUChar("station", 4);   // 4 (RTL) si rien n'est enregistré
   volume  = prefs.getUChar("volume", 9);
   ```
   
   Puis on **vérifie** les valeurs lues : si la liste des stations a été raccourcie, une ancienne valeur pourrait désigner une station qui n'existe plus.

5. **Récepteur IR** activé.

6. **Audio** : on indique les trois broches I2S et le volume.

7. **WiFi** : mode station, reconnexion automatique, puis connexion.

8. **Attente limitée** du WiFi :
   
   ```cpp
   while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(200);
   ```
   
   Au plus 20 secondes. En cas d'échec, l'écran affiche « Pas de WiFi » et le nom du réseau, et le programme **continue quand même** : il se connectera dès que le réseau sera disponible.

*Dans la version 1*, la boucle d'attente du WiFi n'avait pas de limite. Sans réseau, le programme restait bloqué pour toujours, sans message, et la télécommande semblait morte.

On ne lance **pas** la station dans `setup()` : c'est `loop()` qui s'en charge dès qu'il voit le WiFi. Ainsi, le premier démarrage et une reconnexion après une coupure suivent exactement le même chemin.

---

## 12. loop() : la boucle principale

Chaque bloc est une vérification rapide.

**L'audio**

```cpp
audio.loop();
```

En premier, à chaque tour : la bibliothèque télécharge, décode et envoie le son au DAC.

**La télécommande**

```cpp
if (irrecv.decode(&results)) {
  uint32_t code = normaliseCode(results.value);
  traiteTouche(code);
  irrecv.resume();      // prêt pour la touche suivante
}
```

**Le WiFi trouvé ou retrouvé**

```cpp
if (!wifiOK && WiFi.status() == WL_CONNECTED) {
  wifiOK = true;
  configTzTime(TZ_FRANCE, "fr.pool.ntp.org", "pool.ntp.org");
  changeStation(station);
}
```

C'est un **détecteur de changement** : il ne se déclenche qu'au moment où l'on **passe** de « pas de WiFi » à « WiFi ». On lance alors la synchronisation de l'heure par Internet (NTP, en arrière-plan, sans bloquer) et la station.

**Le WiFi perdu** : même principe dans l'autre sens. La reconnexion est automatique (`setAutoReconnect`), et le bloc précédent relancera la station au retour du réseau.

**La station qui ne répond pas**

```cpp
if (wifiOK && !fluxOK && !indispoAffiche && millis() - debutConnexion > 12000) {
```

Pas de son depuis 12 secondes après la demande : message « Station indisponible ». `indispoAffiche` évite de redessiner le message à chaque tour.

**Le flux coupé en cours d'écoute** : si le son passait (`fluxOK`) mais que la bibliothèque ne joue plus (`!audio.isRunning()`), on tente une reconnexion, une seule. Si elle échoue, le chronomètre de 12 s prend le relais.

**Le titre** : s'il a changé, on l'affiche (seulement sur l'écran radio).

**L'horloge et la batterie**

```cpp
if (millis() - tRafraich >= 1000) {
  tRafraich = millis();
  // ...
}
```

C'est le schéma classique « faire quelque chose toutes les N millisecondes » sans `delay()`. L'écriture `millis() - tRafraich` reste juste même quand `millis()` repasse par zéro, ce qui arrive au bout de 49 jours.

**La sauvegarde** : 5 secondes après la dernière modification, on écrit la station et le volume.

---

## 13. Les fonctions appelées par la bibliothèque audio

```cpp
void audio_info(const char *info)            { ... }
void audio_bitrate(const char *info)         { ... }
void audio_showstreamtitle(const char *info) { ... }
// ...
```

Ce sont des fonctions de **rappel** (*callbacks*). On ne les appelle jamais soi-même : c'est la bibliothèque audio qui les appelle, pendant `audio.loop()`, quand elle a quelque chose à signaler. Il suffit qu'elles existent avec le bon nom pour que la bibliothèque les trouve.

| Fonction                                                  | Appelée quand…                                 | Ce qu'on en fait                                                                                          |
| --------------------------------------------------------- | ---------------------------------------------- | --------------------------------------------------------------------------------------------------------- |
| `audio_info`                                              | message d'information (connexion, format…)     | affiché dans le moniteur série ; si le texte contient « stream ready », le flux est bon (`fluxOK = true`) |
| `audio_bitrate`                                           | le débit du flux est connu                     | autre preuve que le son arrive                                                                            |
| `audio_showstreamtitle`                                   | la radio envoie le titre du morceau            | nettoyé des accents, rangé dans `titre`, et `titreChange = true`                                          |
| `audio_showstation`, `audio_lasthost`, `audio_eof_stream` | nom de la station, adresse finale, fin de flux | affichés dans le moniteur série pour le diagnostic                                                        |

**Pourquoi ne pas afficher le titre directement dans `audio_showstreamtitle` ?** Dessiner sur l'écran prend du temps. Les callbacks doivent rendre la main vite à la bibliothèque audio. On se contente donc de **lever un drapeau** (`titreChange`), et c'est `loop()` qui fait l'affichage au moment opportun. C'est une technique très courante : les fonctions appelées « de l'extérieur » notent ce qui s'est passé, la boucle principale agit.

Le test `strstr(info, "HTTP/")` écarte un message d'erreur de serveur (« HTTP/1.1 404 Not Found ») que certains serveurs renvoient à la place du titre.

---

## 14. Modifier le programme

**Ajouter une station** : ajoutez une ligne dans `stations[]`, vérifiez son adresse avec `outils/tester_stations.sh`, recompilez. Les touches 0 à 9 donnent accès aux 10 premières, ⏮ / ⏭ à toutes.

**Changer l'ordre des stations** : déplacez les lignes. Pensez à la station par défaut (`4` dans `setup()` et `station = 4`) si vous voulez démarrer ailleurs au tout premier lancement.

**Changer une couleur** : les constantes `TFT_RED`, `TFT_CYAN`, `TFT_ORANGE`… sont définies par TFT_eSPI (`TFT_GREEN`, `TFT_YELLOW`, `TFT_WHITE`, etc.).

**Une touche ne réagit pas** : ouvrez le moniteur série (115 200 bauds), appuyez sur la touche et relevez la ligne `IR xxxxxxxx -> xxxxxxxx`. Si le code de gauche est une empreinte inconnue, ajoutez-la dans `normaliseCode()`.

**Diagnostic** : le moniteur série affiche toute la vie du programme (connexion WiFi, station demandée, informations de la bibliothèque audio, touches reçues). C'est le premier réflexe en cas de problème.

[← Retour au README](../README.md)
