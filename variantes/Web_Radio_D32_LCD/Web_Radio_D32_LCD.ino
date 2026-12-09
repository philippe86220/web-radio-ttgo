// =====================================================================
//  Web Radio - LOLIN D32 PRO + LCD 2004 I2C + PCM5102A + télécommande IR
//  Adaptation de la version 2 (TTGO T-Display) - décembre 2026
//  Variante testée sur le premier montage (2021, fils Dupont en boîte bois)
//
//  Environnement :
//    - Arduino IDE 1.8.19, carte "LOLIN D32 PRO"
//    - Core ESP32 2.0.17 (pas 3.x / 4.x)
//    - IRremote 2.6.1
//    - ESP32-audioI2S 2.0.x (schreibfaul1)
//    - LiquidCrystal I2C (Frank de Brabander, fonction lcd.init())
//
//  Fichier secrets.h dans le dossier du croquis :
//    #define SECRET_SSID "nom_du_reseau"
//    #define SECRET_PASS "mot_de_passe"
// =====================================================================

#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <Preferences.h>
#include <LiquidCrystal_I2C.h>
#include "IRremote.h"
#include "Audio.h"
#include "time.h"
#include "secrets.h"

// ---------------------------------------------------------------------
// Broches (SDA = 21 et SCL = 22 : broches I2C par défaut de l'ESP32)
// ---------------------------------------------------------------------
#define PIN_IR      2    // sortie du récepteur VS1838B
#define I2S_DOUT   25    // PCM5102A DIN
#define I2S_BCLK   27    // PCM5102A BCK
#define I2S_LRC    26    // PCM5102A LCK

// ---------------------------------------------------------------------
// Écran LCD 2004 (20 colonnes, 4 lignes) avec adaptateur I2C PCF8574
// Adresse 0x27 le plus souvent, 0x3F sur certains modules
// ---------------------------------------------------------------------
#define LCD_ADRESSE  0x27
#define LCD_COLONNES 20
#define LCD_LIGNES    4

// ---------------------------------------------------------------------
// Stations : nom affiché (20 caractères max) + adresse du flux
// ---------------------------------------------------------------------
struct Station {
  const char *nom;
  const char *url;
};

constexpr Station stations[] = {
  {"RTL 2",           "https://streaming-ice.audiomeans.fr/rtl/feed-rtl2-mp3-128"},             // 0
  {"FRANCE INFO",     "http://icecast.radiofrance.fr/franceinfo-midfi.mp3"},                    // 1
  {"FRANCE MUSIQUE",  "http://icecast.radiofrance.fr/francemusique-midfi.mp3"},                 // 2
  {"FRANCE INTER",    "http://icecast.radiofrance.fr/franceinter-midfi.mp3"},                   // 3
  {"RTL",             "https://streaming-ice.audiomeans.fr/rtl/feed-rtl-mp3-128"},              // 4
  {"FRANCE CULTURE",  "http://icecast.radiofrance.fr/franceculture-midfi.mp3"},                 // 5
  {"EUROPE 1",        "http://stream.europe1.fr/europe1.mp3"},                                  // 6
  {"FIP",             "http://icecast.radiofrance.fr/fip-midfi.mp3"},                           // 7
  {"JAZZ RADIO",      "http://jazzradio.ice.infomaniak.ch/jazzradio-high.mp3"},                 // 8
  {"ICI POITOU",      "http://icecast.radiofrance.fr/fbpoitou-midfi.mp3"},                      // 9
  {"NOSTALGIE",       "https://streaming.nrjaudio.fm/oug7girb92oc?origine=tingfm"},             // 10
  {"SKYROCK",         "http://icecast.skyrock.net/s/natio_mp3_128k"},                           // 11
  {"RMC",             "http://audio.bfmtv.com/rmcradio_128.mp3"},                               // 12
  {"RADIO CLASSIQUE", "http://radioclassique.ice.infomaniak.ch/radioclassique-high.mp3"},       // 13
  {"FUN RADIO",       "https://streaming-ice.audiomeans.fr/rtl/feed-funradio-mp3-128"},         // 14
  {"EUROPE 2",        "http://europe2.lmn.fm/europe2.mp3"},                                     // 15
  {"CHERIE FM",       "https://cdnradio.streamakaci.com/cheriefm1.mp3"},                        // 16
  {"NRJ",             "http://cdn.nrjaudio.fm/adwz2/fr/30001/mp3_128.mp3?origine=fluxradios"}   // 17
};
constexpr uint8_t NB_STATIONS = sizeof(stations) / sizeof(stations[0]);

static_assert(NB_STATIONS >= 10,  "Il faut au moins 10 stations pour les touches 0 a 9");
static_assert(sizeof(stations) / sizeof(stations[0]) <= 255, "Trop de stations pour un uint8_t");

// ---------------------------------------------------------------------
// Télécommande NEC 21 touches
// ---------------------------------------------------------------------
constexpr uint32_t T_MARCHE = 0xFFA25D;  // veille / reprise
constexpr uint32_t T_MODE   = 0xFF629D;  // écran infos (WiFi, IP, débit)
constexpr uint32_t T_MUET   = 0xFFE21D;  // muet
constexpr uint32_t T_PLAY   = 0xFF22DD;  // écran horloge
constexpr uint32_t T_PREC   = 0xFF02FD;  // station précédente
constexpr uint32_t T_SUIV   = 0xFFC23D;  // station suivante
constexpr uint32_t T_EQ     = 0xFFE01F;  // volume 6
constexpr uint32_t T_VOLM   = 0xFFA857;  // volume -
constexpr uint32_t T_VOLP   = 0xFF906F;  // volume +
constexpr uint32_t T_RPT    = 0xFF9867;  // volume 10
constexpr uint32_t T_USD    = 0xFFB04F;  // volume 15
constexpr uint32_t T_REPET  = 0xFFFFFFFF; // touche maintenue

constexpr uint32_t TOUCHES_CHIFFRES[10] = {
  0xFF6897, 0xFF30CF, 0xFF18E7, 0xFF7A85, 0xFF10EF,
  0xFF38C7, 0xFF5AA5, 0xFF42BD, 0xFF4AB5, 0xFF52AD
};

// Empreintes (hash) renvoyées par IRremote 2.6.1 quand le décodage NEC échoue
uint32_t normaliseCode(uint32_t c) {
  switch (c) {
    case 0xE318261B: return T_MARCHE;
    case 0x00511DBB: return T_MODE;
    case 0xEE886D7F: return T_MUET;
    case 0x52A3D41F: return T_PLAY;
    case 0xD7E84B1B: return T_PREC;
    case 0x20FE4DBB: return T_SUIV;
    case 0xF076C13B: return T_EQ;
    case 0xA3C8EDDB: return T_VOLM;
    case 0xE5CFBD7F: return T_VOLP;
    case 0x97483BFB: return T_RPT;
    case 0xF0C41643: return T_USD;
    case 0xC101E57B: return 0xFF6897; // 0
    case 0x9716BE3F: return 0xFF30CF; // 1
    case 0x3D9AE3F7: return 0xFF18E7; // 2
    case 0x6182021B: return 0xFF7A85; // 3
    case 0x8C22657B: return 0xFF10EF; // 4
    case 0x488F3CBB: return 0xFF38C7; // 5
    case 0x0449E79F: return 0xFF5AA5; // 6
    case 0x32C6FDF7: return 0xFF42BD; // 7
    case 0x1BC0157B: return 0xFF4AB5; // 8
    case 0x3EC3FC1B: return 0xFF52AD; // 9
    default:         return c;
  }
}

// ---------------------------------------------------------------------
// Objets et état du programme
// ---------------------------------------------------------------------
LiquidCrystal_I2C lcd(LCD_ADRESSE, LCD_COLONNES, LCD_LIGNES);
IRrecv irrecv(PIN_IR);
decode_results results;
Audio audio;
Preferences prefs;

// Machine à états de l'affichage
enum Ecran { ECRAN_RADIO, ECRAN_HORLOGE, ECRAN_INFOS };
Ecran ecran = ECRAN_RADIO;

uint8_t station = 4;          // RTL par défaut
int     volume  = 9;          // 0 à 21
bool    muet    = false;
bool    veille  = false;      // radio arrêtée, écran éteint

bool wifiOK = false;
bool fluxOK = false;
bool indispoAffiche = false;
unsigned long debutConnexion = 0;

char titre[128] = "";
bool titreChange = false;
int  debitKbps = 0;           // débit du flux en kbit/s (écran infos)

bool aSauver = false;
unsigned long tSauve = 0;

uint32_t derniereTouche = 0;
unsigned long tDerniereTouche = 0;
unsigned long tRafraich = 0;

constexpr const char *TZ_FRANCE = "CET-1CEST,M3.5.0,M10.5.0/3"; // heure d'été automatique

const char *JOURS[7] = {"Dimanche", "Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi"};

// ---------------------------------------------------------------------
// Utilitaires
// ---------------------------------------------------------------------

// Remplace les lettres accentuées UTF-8 (l'écran LCD n'en a pas)
void nettoieUTF8(const char *src, char *dst, size_t taille) {
  size_t j = 0;
  for (size_t i = 0; src[i] && j < taille - 1; i++) {
    uint8_t c = (uint8_t)src[i];
    if (c < 0x80) { dst[j++] = (char)c; continue; }
    if (c == 0xC3 && src[i + 1]) {
      uint8_t d = (uint8_t)src[++i];
      char r = 0;
      if      (d >= 0xA0 && d <= 0xA5) r = 'a';
      else if (d == 0xA7)              r = 'c';
      else if (d >= 0xA8 && d <= 0xAB) r = 'e';
      else if (d >= 0xAC && d <= 0xAF) r = 'i';
      else if (d >= 0xB2 && d <= 0xB6) r = 'o';
      else if (d >= 0xB9 && d <= 0xBC) r = 'u';
      else if (d >= 0x80 && d <= 0x85) r = 'A';
      else if (d == 0x87)              r = 'C';
      else if (d >= 0x88 && d <= 0x8B) r = 'E';
      else if (d >= 0x8C && d <= 0x8F) r = 'I';
      else if (d >= 0x92 && d <= 0x96) r = 'O';
      else if (d >= 0x99 && d <= 0x9C) r = 'U';
      if (r) dst[j++] = r;
    } else if (c == 0xE2 && src[i + 1] && src[i + 2]) {
      i += 2;
      dst[j++] = '\'';
    }
  }
  dst[j] = 0;
}

void planifieSauvegarde() {
  aSauver = true;
  tSauve = millis();
}

// ---------------------------------------------------------------------
// Affichage LCD 20 x 4
//   ligne 0 : nom de la station
//   ligne 1 : volume
//   lignes 2-3 : titre du morceau ou message d'état
// ---------------------------------------------------------------------

// Écrit une ligne complète : complétée par des espaces, coupée à 20 caractères.
// On réécrit toujours la ligne entière plutôt que d'effacer l'écran : pas de clignotement.
void ecritLigne(uint8_t ligne, const char *texte) {
  char buf[LCD_COLONNES + 1];
  snprintf(buf, sizeof(buf), "%-20s", texte);
  lcd.setCursor(0, ligne);
  lcd.print(buf);
}

// Affiche un texte sur les lignes 2 et 3, coupé de préférence entre deux mots
void afficheBas(const char *texte) {
  size_t n = strlen(texte);
  size_t coupe = n;
  if (n > LCD_COLONNES) {
    coupe = LCD_COLONNES;
    for (size_t k = LCD_COLONNES; k > 10; k--) {
      if (texte[k] == ' ') { coupe = k; break; }
    }
  }
  char l1[LCD_COLONNES + 1];
  memcpy(l1, texte, coupe);
  l1[coupe] = 0;
  const char *reste = texte + coupe;
  while (*reste == ' ') reste++;
  ecritLigne(2, l1);
  ecritLigne(3, reste);       // au-delà de 40 caractères, le titre est coupé
}

void afficheVolume() {
  char buf[LCD_COLONNES + 1];
  if (muet) snprintf(buf, sizeof(buf), "MUET");
  else      snprintf(buf, sizeof(buf), "Volume : %d", volume);
  ecritLigne(1, buf);
}

void afficheRadio() {
  ecritLigne(0, stations[station].nom);
  afficheVolume();
  if (!wifiOK)              afficheBas("Pas de WiFi...");
  else if (indispoAffiche)  afficheBas("Station indisponible");
  else if (titre[0])        afficheBas(titre);
  else if (!fluxOK)         afficheBas("Connexion...");
  else                      afficheBas("");
}

void afficheHorloge() {
  ecritLigne(0, stations[station].nom);
  ecritLigne(1, "");
  time_t maintenant = time(nullptr);
  if (maintenant < 1700000000) {          // heure pas encore reçue
    ecritLigne(2, "Synchro heure...");
    ecritLigne(3, "");
    return;
  }
  struct tm *t = localtime(&maintenant);
  char date[LCD_COLONNES + 1];
  char heure[LCD_COLONNES + 1];
  snprintf(date, sizeof(date), "%s %02d/%02d/%04d",
           JOURS[t->tm_wday], t->tm_mday, t->tm_mon + 1, t->tm_year + 1900);
  snprintf(heure, sizeof(heure), "      %02d:%02d:%02d",
           t->tm_hour, t->tm_min, t->tm_sec);
  ecritLigne(2, date);
  ecritLigne(3, heure);
}

void afficheInfos() {
  char buf[LCD_COLONNES + 1];
  snprintf(buf, sizeof(buf), "WiFi: %s", wifiOK ? SECRET_SSID : "deconnecte");
  ecritLigne(0, buf);
  snprintf(buf, sizeof(buf), "IP: %s", wifiOK ? WiFi.localIP().toString().c_str() : "-");
  ecritLigne(1, buf);
  if (wifiOK) snprintf(buf, sizeof(buf), "Signal: %d dBm", WiFi.RSSI());
  else        snprintf(buf, sizeof(buf), "Signal: -");
  ecritLigne(2, buf);
  if (fluxOK && debitKbps > 0) snprintf(buf, sizeof(buf), "Debit: %d kbit/s", debitKbps);
  else                         snprintf(buf, sizeof(buf), "Debit: -");
  ecritLigne(3, buf);
}

void redessine() {
  switch (ecran) {
    case ECRAN_RADIO:   afficheRadio();   break;
    case ECRAN_HORLOGE: afficheHorloge(); break;
    case ECRAN_INFOS:   afficheInfos();   break;
  }
}

// ---------------------------------------------------------------------
// Radio
// ---------------------------------------------------------------------
void changeStation(uint8_t n) {
  station = n;
  ecran = ECRAN_RADIO;
  titre[0] = 0;
  fluxOK = false;
  debitKbps = 0;
  indispoAffiche = false;
  afficheRadio();
  Serial.printf("\n>>> Station %u : %s\n", n, stations[n].nom);
  if (wifiOK) audio.connecttohost(stations[n].url);
  debutConnexion = millis();
  planifieSauvegarde();
}

void appliqueVolume() {
  audio.setVolume(muet ? 0 : volume);
  if (ecran == ECRAN_RADIO) afficheVolume();
  planifieSauvegarde();
}

void entreVeille() {
  veille = true;
  audio.stopSong();
  fluxOK = false;
  lcd.clear();
  lcd.noBacklight();
  Serial.println("Veille");
}

void sortVeille() {
  veille = false;
  lcd.backlight();
  Serial.println("Reprise");
  changeStation(station);
}

void traiteTouche(uint32_t code) {
  // Touche maintenue : on ne répète que le volume
  if (code == T_REPET) {
    if (!veille && (derniereTouche == T_VOLP || derniereTouche == T_VOLM) &&
        millis() - tDerniereTouche > 150) {
      code = derniereTouche;
    } else return;
  } else {
    derniereTouche = code;
  }
  tDerniereTouche = millis();

  // En veille, n'importe quelle touche relance la radio
  if (veille) { sortVeille(); return; }

  // Touches 0 à 9 : accès direct
  for (uint8_t k = 0; k < 10; k++) {
    if (code == TOUCHES_CHIFFRES[k]) {
      if (k < NB_STATIONS) changeStation(k);
      return;
    }
  }

  switch (code) {
    case T_MARCHE: entreVeille(); break;
    case T_MODE:   ecran = (ecran == ECRAN_INFOS)   ? ECRAN_RADIO : ECRAN_INFOS;   redessine(); break;
    case T_PLAY:   ecran = (ecran == ECRAN_HORLOGE) ? ECRAN_RADIO : ECRAN_HORLOGE; redessine(); break;
    case T_MUET:   muet = !muet; appliqueVolume(); break;
    case T_PREC:   changeStation((station + NB_STATIONS - 1) % NB_STATIONS); break;
    case T_SUIV:   changeStation((station + 1) % NB_STATIONS); break;
    case T_VOLM:   muet = false; if (volume > 0)  volume--; appliqueVolume(); break;
    case T_VOLP:   muet = false; if (volume < 21) volume++; appliqueVolume(); break;
    case T_EQ:     muet = false; volume = 6;  appliqueVolume(); break;
    case T_RPT:    muet = false; volume = 10; appliqueVolume(); break;
    case T_USD:    muet = false; volume = 15; appliqueVolume(); break;
    default:       Serial.println("  touche inconnue"); break;
  }
}

// ---------------------------------------------------------------------
// Setup
// ---------------------------------------------------------------------
void setup() {
  Serial.begin(115200);

  lcd.init();                 // démarre aussi le bus I2C (SDA 21, SCL 22)
  lcd.backlight();

  prefs.begin("radio", false);
  station = prefs.getUChar("station", 4);
  volume  = prefs.getUChar("volume", 9);
  if (station >= NB_STATIONS) station = 4;
  if (volume > 21) volume = 9;

  irrecv.enableIRIn();

  audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
  audio.setVolume(volume);

  ecritLigne(0, stations[station].nom);
  afficheVolume();
  afficheBas("Connexion WiFi...");

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(SECRET_SSID, SECRET_PASS);

  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(200);

  if (WiFi.status() != WL_CONNECTED) {
    ecritLigne(2, "Pas de WiFi");
    ecritLigne(3, SECRET_SSID);
    Serial.printf("WiFi : echec (statut %d)\n", WiFi.status());
  }
  // La station est lancée dans loop() dès que le WiFi est là
}

// ---------------------------------------------------------------------
// Loop
// ---------------------------------------------------------------------
void loop() {
  audio.loop();

  // Télécommande
  if (irrecv.decode(&results)) {
    uint32_t code = normaliseCode(results.value);
    Serial.printf("IR %08lX -> %08X\n", results.value, code);
    traiteTouche(code);
    irrecv.resume();
  }

  // WiFi (re)trouvé
  if (!wifiOK && WiFi.status() == WL_CONNECTED) {
    wifiOK = true;
    Serial.print("WiFi OK, IP ");
    Serial.println(WiFi.localIP());
    configTzTime(TZ_FRANCE, "fr.pool.ntp.org", "pool.ntp.org");
    if (!veille) changeStation(station);
  }
  // WiFi perdu
  if (wifiOK && WiFi.status() != WL_CONNECTED) {
    wifiOK = false;
    fluxOK = false;
    if (!veille && ecran == ECRAN_RADIO) afficheBas("WiFi perdu...");
  }

  if (!veille) {
    // Station qui ne répond pas
    if (wifiOK && !fluxOK && !indispoAffiche && millis() - debutConnexion > 12000) {
      indispoAffiche = true;
      Serial.println("  station indisponible");
      if (ecran == ECRAN_RADIO) afficheBas("Station indisponible");
    }

    // Flux coupé en cours d'écoute : une tentative de reconnexion
    if (wifiOK && fluxOK && !audio.isRunning()) {
      fluxOK = false;
      Serial.println("  flux interrompu, reconnexion");
      audio.connecttohost(stations[station].url);
      debutConnexion = millis();
    }

    // Titre du morceau
    if (titreChange && ecran == ECRAN_RADIO) {
      titreChange = false;
      afficheBas(titre);
    }

    // Rafraîchissement horloge / infos chaque seconde
    if (millis() - tRafraich >= 1000) {
      tRafraich = millis();
      if (ecran == ECRAN_HORLOGE) afficheHorloge();
      if (ecran == ECRAN_INFOS)   afficheInfos();
    }
  }

  // Sauvegarde différée (évite d'user la mémoire flash)
  if (aSauver && millis() - tSauve > 5000) {
    aSauver = false;
    prefs.putUChar("station", station);
    prefs.putUChar("volume", (uint8_t)volume);
  }
}

// ---------------------------------------------------------------------
// Fonctions appelées par la bibliothèque Audio
// ---------------------------------------------------------------------
void audio_info(const char *info) {
  Serial.print("info        "); Serial.println(info);
  if (strstr(info, "stream ready")) fluxOK = true;
}
void audio_bitrate(const char *info) {
  Serial.print("bitrate     "); Serial.println(info);
  fluxOK = true;
  debitKbps = atoi(info) / 1000;
}
void audio_showstreamtitle(const char *info) {
  Serial.print("streamtitle "); Serial.println(info);
  if (!info[0] || strstr(info, "HTTP/")) return;
  nettoieUTF8(info, titre, sizeof(titre));
  titreChange = true;
}
void audio_showstation(const char *info) {
  Serial.print("station     "); Serial.println(info);
}
void audio_lasthost(const char *info) {
  Serial.print("lasthost    "); Serial.println(info);
}
void audio_eof_stream(const char *info) {
  Serial.print("eof_stream  "); Serial.println(info);
}
