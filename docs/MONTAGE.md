# Montage pas à pas

Ce guide explique **comment** assembler la radio et **pourquoi** chaque branchement est fait ainsi. Il se termine par les mesures au multimètre qui permettent de trouver une panne.

[← Retour au README](../README.md)

---

## 1. Comprendre le principe

La radio est faite de trois blocs qui « parlent » entre eux :

```
  Internet ──WiFi──► ┌─────────────────┐  I2S (3 fils)  ┌───────────┐  jack  ┌──────────┐
                     │  T-Display       │ ─────────────► │ PCM5102A  │ ─────► │ enceinte │
  Télécommande ─IR─► │  (ESP32 + écran) │                │   (DAC)   │        │ amplifiée│
       VS1838B ────► └─────────────────┘                └───────────┘        └──────────┘
                              ▲
                     LiPo ──► │ (connecteur batterie, recharge USB-C)
```

- **La T-Display** est le cerveau : un microcontrôleur ESP32 avec WiFi et un petit écran couleur. Elle télécharge le flux de la radio (de la musique compressée en MP3), le **décode** en nombres qui représentent le son, et envoie ces nombres au module audio.
- **Le PCM5102A** est un **DAC** (*Digital to Analog Converter*, convertisseur numérique → analogique). Il transforme ces nombres en une vraie tension qui varie comme le son, utilisable par une enceinte.
- **Le VS1838B** reçoit la lumière infrarouge de la télécommande et la transforme en impulsions électriques que l'ESP32 sait lire.

### Le bus I2S en deux mots

L'ESP32 et le DAC communiquent par un bus appelé **I2S** (*Inter-IC Sound*), conçu pour transporter du son numérique. Il utilise trois fils :

| Fil | Nom sur le module | Rôle |
|---|---|---|
| **BCK** | *Bit Clock* | le « métronome » : un top à chaque bit transmis |
| **LCK** (ou LRCK, WS) | *Left/Right Clock* | indique si l'échantillon en cours est pour le canal **gauche** ou **droit** |
| **DIN** | *Data In* | les données du son elles-mêmes |

Pour un flux à 48 kHz en stéréo 16 bits, BCK bat à plus d'1,5 million de tops par seconde. C'est pourquoi des fils courts et des soudures propres sont importants.

---

## 2. Liste du matériel

Voir le tableau du [README](../README.md#matériel). Outils : fer à souder à panne fine (320–350 °C), soudure, flux, multimètre, pince coupante, gaine thermorétractable.

---

## 3. Tester d'abord sur une plaque d'essai (breadboard)

![Essai sur breadboard](../images/breadboard.jpg)

Avant de souder quoi que ce soit, tout a été câblé sur une plaque d'essai avec des fils Dupont. C'est **fortement conseillé** :

1. on vérifie que chaque composant fonctionne ;
2. on vérifie le programme et les bibliothèques ;
3. on ne soude qu'un montage dont on sait qu'il marche.

Câblez selon le [tableau du README](../README.md#câblage), téléversez le programme, et vérifiez : écran, son, télécommande. Seulement ensuite, passez à la soudure.

---

## 4. Le module PCM5102A : à préparer avant tout

C'est le composant le plus délicat. Deux choses à vérifier **avant** de le monter :

### 4.1. Relier SCK à la masse

À côté de l'inscription **SCK** se trouvent **deux minuscules pastilles côte à côte**. Reliez-les avec une goutte de soudure : cela met la broche SCK à la masse.

*Pourquoi ?* SCK est l'entrée d'une « horloge système » rapide que certains appareils fournissent au DAC. L'ESP32 ne la fournit pas ici. Quand SCK est à la masse, la puce fabrique cette horloge elle-même à partir de BCK. Si SCK reste « en l'air », elle capte des parasites, ne sait pas quoi faire et **reste muette**. C'est exactement la panne qui a été rencontrée sur l'ancien montage.

Si le pont est trop petit pour votre fer, reliez la broche SCK à la broche GND du module par un petit fil, côté soudures.

### 4.2. Les broches du module, face et dos

| Face (côté composants) | Dos (côté soudures) |
|---|---|
| ![Face du module](../images/pcm5102a_face.jpg) | ![Dos du module](../images/pcm5102a_dos.jpg) |

La face n'indique que des numéros et des lettres. Le **dos donne les vrais noms**. Voici la correspondance pour la rangée de 9 broches du côté :

| Face | Dos | Rôle | À brancher ? |
|---|---|---|---|
| 1 | **FLT** | réglage du filtre | non (pont H1L) |
| 2 | **DEMP** | réglage de la désaccentuation | non (pont H2L) |
| 3 | **XSMT** | muet / son actif | non (pont H3L) |
| 4 | **FMT** | réglage du format des données | non (pont H4L) |
| *(sans repère)* | **A3V3** | 3,3 V analogique **produit par le module** | non : c'est une sortie, ne rien y relier |
| G | **AGND** | masse audio | seulement pour une sortie audio par fils |
| R | **ROUT** | sortie audio, canal **droit** | idem |
| G | **AGND** | masse audio | idem |
| L | **LOUT** | sortie audio, canal **gauche** | idem |

Les cinq dernières broches donnent les mêmes signaux que le jack. Elles servent si l'on veut câbler la sortie audio directement, sans fiche, par exemple vers un petit amplificateur.

### 4.3. Les quatre ponts de réglage (H1L à H4L)

Ils règlent le comportement de la puce. Au dos du module, chaque pont est un **groupe de trois pastilles** marqué **H•L** (H1L, H2L, H3L, H4L) : la pastille du milieu est reliée à la broche de la puce, et une goutte de soudure la relie soit à la pastille **H** (*High* = 3,3 V), soit à la pastille **L** (*Low* = masse) :

| Pont | Broche de la puce | Réglage voulu | Explication |
|---|---|---|---|
| 1 | FLT | **L** | filtre numérique normal |
| 2 | DEMP | **L** | pas de désaccentuation (inutile pour la radio) |
| 3 | XSMT | **H** | **son actif**. Sur L, le module est en muet permanent |
| 4 | FMT | **L** | format I2S standard, celui qu'envoie l'ESP32 |

Ils sont normalement **déjà bien réglés d'usine**. Vous n'avez rien à brancher sur les broches 1 à 4 : c'est ce que signifient les croix « non connecté » et la note du schéma. En cas de doute, la mesure de tension du § 8.2 tranche : environ 3,3 V sur la broche 3, environ 0 V sur les broches 1, 2 et 4.

### 4.4. Soudures rapides

La puce supporte mal la chaleur prolongée et l'électricité statique. Soudez **2 à 3 secondes par broche** au maximum, laissez refroidir entre deux essais, et touchez un objet métallique relié à la terre avant de manipuler le module.

---

## 5. Préparer la plaque à trous

![Plaque côté composants](../images/plaque_dessus.jpg)

Le principe retenu : **les modules ne sont jamais soudés directement**. On soude des **barrettes femelles** sur la plaque, et les modules s'y enfichent. Avantages : on peut retirer la T-Display pour la reprogrammer ailleurs, remplacer un module en panne en quelques secondes, et les modules ne voient jamais le fer (sauf pour leurs barrettes mâles).

Sur la photo :

- les deux **barrettes de 10** (au centre et en bas) reçoivent la T-Display ;
- la **barrette de 6** (à droite) reçoit le PCM5102A ;
- la **barrette de 3** (à gauche) reçoit le récepteur IR, dont les pattes sont pliées à 90° pour qu'il regarde vers l'avant ;
- l'**interrupteur** est en haut.

Astuce pour des barrettes bien droites : enfichez-les sur le module, posez l'ensemble sur la plaque, puis soudez une seule broche à chaque extrémité. Vérifiez l'alignement, puis soudez les autres. Les **barrettes de 10** auraient du être des **barrettes de 12** mais je n'en avais plus.

---

## 6. Câbler

![Plaque côté soudures](../images/plaque_dessous.jpg)

Le câblage se fait côté soudures, fil par fil, en suivant le [schéma](../schema/schema_web_radio.png). Quelques conseils :

- **Un code couleur** aide énormément : rouge pour le 3,3 V et le +, noir pour la masse, une couleur par signal.
- Commencez par les **alimentations** (3V3 et GND), puis les **signaux** (BCK, LCK, DIN, IR).
- Contrôlez chaque fil **au multimètre en continuité** juste après l'avoir soudé (voir § 8).
- Attention aux **ponts de soudure** accidentels entre deux pastilles voisines.

### Pourquoi ces broches-là ?

- **GPIO 25, 26, 27** : broches libres sur le connecteur de la T-Display, capables de sortir un signal rapide. N'importe quelles broches de sortie conviendraient pour l'I2S, puisque l'ESP32 peut aiguiller ses signaux vers presque toutes ses broches. Ce trio est un choix courant.
- **GPIO 2** pour l'IR : une broche libre du connecteur gauche.
- **À éviter** : les GPIO 4, 5, 16, 18, 19, 23 (utilisés par l'écran), 0 et 35 (boutons), 34 et 14 (mesure de la batterie), et les 36 à 39, qui ne peuvent être que des entrées.

---

## 7. Batterie, interrupteur et recharge

```
 LiPo (+) ──► interrupteur ──► fil rouge du câble JST ──► connecteur batterie de la T-Display
 LiPo (−) ───────────────────► fil noir  du câble JST ──►        (au dos de la carte)
```

- Utilisez le **câble JST-GH 1,25 mm fourni** avec la T-Display (il était caché sous la mousse de la boîte).
- L'interrupteur à 3 broches : la broche du **milieu** est le point commun, reliée **directement au fil rouge du câble JST** de la carte TTGO (le gros fil rouge sur la photo) ; une broche extérieure va au **+ de la batterie** ; l'autre reste libre. Selon la position du curseur, la batterie est reliée ou non.
- ⚠️ Le circuit de la batterie doit rester **séparé du 3,3 V** du montage. Le fil qui va de l'interrupteur au connecteur JST ne doit passer par aucun autre point. Le 3,3 V qui alimente le DAC et le récepteur IR vient **uniquement** de la broche 3V3 de la T-Display : c'est son régulateur qui transforme les 3,7 à 4,2 V de la batterie en 3,3 V.
- **Pourquoi couper le + et pas le − ?** La masse doit rester commune à tout le montage, y compris ce qui est branché dessus (câble USB vers le PC, enceinte sur le jack). Si on coupait le −, le courant pourrait trouver un autre chemin de retour par ces masses, et la radio ne serait pas vraiment éteinte. Règle générale : on coupe l'alimentation, jamais la masse.
- **Recharge** : la T-Display a un chargeur LiPo intégré. USB-C branché et interrupteur sur marche, elle recharge la batterie tout en faisant fonctionner la radio.
- Isolez chaque soudure de fil de batterie avec de la **gaine thermorétractable**. Une LiPo en court-circuit peut chauffer dangereusement.

> ⚠️ **Contrôle obligatoire** avant de brancher la batterie sur la carte : multimètre en tension continue, vous devez lire environ **+3,7 V** (entre 3,3 et 4,2 V) sur le fil qui arrive au **+** marqué près du connecteur de la carte. Les couleurs des câbles ne sont pas toujours fiables.

---

## 8. Mesures de contrôle au multimètre

Ces mesures permettent de localiser une panne. Elles ont toutes servi pendant la remise en route de 2026.

### 8.1. Carte débranchée : continuité (position « ))) » qui bipe)

| Entre… | …et | Doit biper |
|---|---|---|
| GPIO 27 de la T-Display | BCK du module | ✔ |
| GPIO 26 | LCK | ✔ |
| GPIO 25 | DIN | ✔ |
| GPIO 2 | OUT du VS1838B | ✔ |
| **SCK du module** | **GND du module** | ✔ |
| 3V3 | GND | ✘ (sinon court-circuit !) |

### 8.2. Carte alimentée : tensions (position V⎓, pointe noire sur GND)

| Point mesuré | Valeur attendue | Si c'est faux |
|---|---|---|
| VIN du module | ≈ 3,3 V | alimentation coupée : soudure, fil, interrupteur |
| BCK et LCK du module (radio en marche) | ≈ 1,6 V | aucun signal : fil coupé, mauvaise broche |
| DIN du module | entre 0 et 3,3 V, fluctuant | pas de données |
| Broche 3 (XSMT) | ≈ 3,3 V | module en muet : pont 3 à basculer sur H |
| Broches 1, 2, 4 | ≈ 0 V | mauvais réglage des ponts |
| SCK | 0 V | voir § 4.1 |

*Pourquoi 1,6 V sur une horloge ?* Le multimètre ne peut pas suivre un signal aussi rapide. Il affiche la **moyenne** d'un signal carré qui alterne entre 0 et 3,3 V, soit environ la moitié. Une valeur fixe à 0 V ou à 3,3 V signifie que le signal n'arrive pas.

### 8.3. Sortie audio (position V~, alternatif)

Pour cette mesure, téléversez le programme de test [`outils/test_son_PCM5102A`](../outils/test_son_PCM5102A/test_son_PCM5102A.ino), qui envoie un son continu (un « la » à 440 Hz) sans WiFi ni bibliothèque audio. Mesurez sur les **quatre dernières broches de la rangée du côté**, près du jack (voir le tableau du § 4.2) :

| Face | Dos | Signal |
|---|---|---|
| **L** | LOUT | sortie audio, canal **gauche** (*Left*) |
| **R** | ROUT | sortie audio, canal **droit** (*Right*) |
| **G** (les deux) | AGND | masse audio (*Ground*), reliées entre elles et au GND du module |

Ne confondez pas avec la broche sans repère juste avant le premier G (**A3V3** au dos) : c'est l'alimentation analogique interne, qui affiche environ 3,3 V en continu et ne doit être reliée à rien.

Multimètre en **V~** (alternatif), pointe **noire sur une broche G**, pointe **rouge sur L**, puis sur **R**. Avec le « la » du programme de test, vous devez lire **quelques dizaines à quelques centaines de millivolts** sur chacune.

Ce sont les mêmes signaux que dans le jack 3,5 mm : la **pointe** de la fiche correspond à **L**, la **bague** à **R** et le **corps** à **G**.

- Tensions de 8.2 correctes mais **0 V en alternatif** : la puce PCM5102A est hors service, il faut remplacer le module.
- Millivolts présents mais pas de son : le problème est dans le jack, le câble ou l'enceinte.

---

## 9. Montage final

![Montage final](../images/montage_final.jpg)

La plaque est fixée par des entretoises sur un support en bois, avec la batterie à l'arrière. Le récepteur IR dépasse sur le côté pour bien voir la télécommande, et la sortie jack du module part vers une enceinte Bluetooth/jack amplifiée.

[← Retour au README](../README.md)
