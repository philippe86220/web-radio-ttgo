// =====================================================================
//  Web Radio - TTGO T-Display + PCM5102A + télécommande IR
//  Version 2 - décembre 2026 (version 1 : 09 fév 2022)
//
//  Environnement testé :
//    - Arduino IDE 1.8.19, carte "ESP32 Dev Module"
//    - Core ESP32 2.0.17 (pas 3.x / 4.x)
//    - IRremote 2.6.1
//    - ESP32-audioI2S 2.0.x (schreibfaul1)
//    - TFT_eSPI avec Setup25_TTGO_T_Display.h
//    - Partition : "Default 4MB with spiffs" (Huge APP si "Sketch too big")
//
//  Fichier secrets.h dans le dossier du croquis :
//    #define SECRET_SSID "nom_du_reseau"
//    #define SECRET_PASS "mot_de_passe"
// =====================================================================

#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <TFT_eSPI.h>
#include "IRremote.h"
#include "Audio.h"
#include "time.h"
#include "secrets.h"

// ---------------------------------------------------------------------
// Broches
// ---------------------------------------------------------------------
#define PIN_IR      2    // sortie du récepteur VS1838B
#define I2S_DOUT   25    // PCM5102A DIN
#define I2S_BCLK   27    // PCM5102A BCK
#define I2S_LRC    26    // PCM5102A LCK
#define PIN_BATT   34    // tension batterie (pont diviseur /2 de la T-Display)
#define PIN_ADC_EN 14    // active le pont diviseur de mesure

// ---------------------------------------------------------------------
// Stations : nom affiché (13 caractères max) + adresse du flux
// Testez les adresses avec le script tester_stations.sh
// ---------------------------------------------------------------------
struct Station {
  const char *nom;
  const char *url;
};

// constexpr : tableau calculé à la compilation et rangé en mémoire flash
constexpr Station stations[] = {
  {"RTL 2",         "https://streaming-ice.audiomeans.fr/rtl/feed-rtl2-mp3-128"},             // 0
  {"FRANCE INFO",   "http://icecast.radiofrance.fr/franceinfo-midfi.mp3"},                    // 1
  {"FR MUSIQUE",    "http://icecast.radiofrance.fr/francemusique-midfi.mp3"},                 // 2
  {"FRANCE INTER",  "http://icecast.radiofrance.fr/franceinter-midfi.mp3"},                   // 3
  {"RTL",           "https://streaming-ice.audiomeans.fr/rtl/feed-rtl-mp3-128"},              // 4
  {"FR CULTURE",    "http://icecast.radiofrance.fr/franceculture-midfi.mp3"},                 // 5
  {"EUROPE 1",      "http://stream.europe1.fr/europe1.mp3"},                                  // 6
  {"FIP",           "http://icecast.radiofrance.fr/fip-midfi.mp3"},                           // 7
  {"JAZZ RADIO",    "http://jazzradio.ice.infomaniak.ch/jazzradio-high.mp3"},                 // 8
  {"ICI POITOU",    "http://icecast.radiofrance.fr/fbpoitou-midfi.mp3"},                      // 9
  {"NOSTALGIE",     "https://streaming.nrjaudio.fm/oug7girb92oc?origine=tingfm"},             // 10
  {"SKYROCK",       "http://icecast.skyrock.net/s/natio_mp3_128k"},                           // 11
  {"RMC",           "http://audio.bfmtv.com/rmcradio_128.mp3"},                               // 12
  {"R. CLASSIQUE",  "http://radioclassique.ice.infomaniak.ch/radioclassique-high.mp3"},       // 13
  {"FUN RADIO",     "https://streaming-ice.audiomeans.fr/rtl/feed-funradio-mp3-128"},         // 14
  {"EUROPE 2",      "http://europe2.lmn.fm/europe2.mp3"},                                     // 15
  {"CHERIE FM",     "https://cdnradio.streamakaci.com/cheriefm1.mp3"},                        // 16
  {"NRJ",           "http://cdn.nrjaudio.fm/adwz2/fr/30001/mp3_128.mp3?origine=fluxradios"}   // 17
};
constexpr uint8_t NB_STATIONS = sizeof(stations) / sizeof(stations[0]);

// Vérifications faites par le compilateur (aucun coût sur la carte)
static_assert(NB_STATIONS >= 10,  "Il faut au moins 10 stations pour les touches 0 a 9");
static_assert(sizeof(stations) / sizeof(stations[0]) <= 255, "Trop de stations pour un uint8_t");

// ---------------------------------------------------------------------
// Télécommande NEC 21 touches
// ---------------------------------------------------------------------
constexpr uint32_t T_MARCHE = 0xFFA25D;  // écran allumé / éteint
constexpr uint32_t T_MODE   = 0xFF629D;  // écran batterie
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

// Avec IRremote 2.6.1 sur le core 2.0.17, le décodage NEC échoue parfois
// et la bibliothèque renvoie une empreinte (hash) : on la convertit.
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
TFT_eSPI tft = TFT_eSPI();
IRrecv irrecv(PIN_IR);
decode_results results;
Audio audio;
Preferences prefs;

enum Ecran { ECRAN_RADIO, ECRAN_HORLOGE, ECRAN_BATTERIE };
Ecran ecran = ECRAN_RADIO;

uint8_t station = 4;          // RTL par défaut
int     volume  = 9;          // 0 à 21
bool    muet    = false;
bool    ecranAllume = true;

bool wifiOK = false;
bool fluxOK = false;          // le flux est décodé
bool indispoAffiche = false;
unsigned long debutConnexion = 0;

char titre[128] = "";
bool titreChange = false;

bool aSauver = false;
unsigned long tSauve = 0;

uint32_t derniereTouche = 0;
unsigned long tDerniereTouche = 0;
unsigned long tRafraich = 0;

// Le premier const protège le texte, constexpr protège le pointeur lui-même
constexpr const char *TZ_FRANCE = "CET-1CEST,M3.5.0,M10.5.0/3"; // heure d'été automatique

// ---------------------------------------------------------------------
// Utilitaires
// ---------------------------------------------------------------------

// Remplace les lettres accentuées UTF-8 (la police de l'écran n'en a pas)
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
      i += 2;                 // apostrophe typographique, guillemets...
      dst[j++] = '\'';
    }
    // autres octets non ASCII ignorés
  }
  dst[j] = 0;
}

void planifieSauvegarde() {
  aSauver = true;
  tSauve = millis();
}

float tensionBatterie() {
  return analogReadMilliVolts(PIN_BATT) * 2 / 1000.0f;
}

void allumeEcran(bool on) {
  ecranAllume = on;
#ifdef TFT_BL
  digitalWrite(TFT_BL, on ? TFT_BACKLIGHT_ON : !TFT_BACKLIGHT_ON);
#endif
}

// ---------------------------------------------------------------------
// Affichage (écran 240 x 135 en paysage)
// ---------------------------------------------------------------------
void afficheVolume() {
  tft.setTextSize(3);
  tft.setTextColor(TFT_RED, TFT_BLACK);
  tft.fillRect(0, 32, 240, 24, TFT_BLACK);
  tft.setCursor(0, 32);
  if (muet) tft.print("MUET");
  else {
    tft.print("VOLUME : ");
    tft.print(volume);
  }
}

void afficheTitre(const char *texte, uint16_t couleur) {
  tft.fillRect(0, 64, 240, 71, TFT_BLACK);
  tft.setTextSize(2);
  tft.setTextColor(couleur, TFT_BLACK);
  tft.setCursor(0, 66);
  tft.print(texte);           // retour à la ligne automatique (20 car./ligne)
}

void afficheRadio() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextSize(3);
  tft.setTextColor(TFT_RED, TFT_BLACK);
  tft.setCursor(0, 0);
  tft.print(stations[station].nom);
  afficheVolume();
  if (!wifiOK)              afficheTitre("Pas de WiFi...", TFT_ORANGE);
  else if (indispoAffiche)  afficheTitre("Station\nindisponible", TFT_ORANGE);
  else if (titre[0])        afficheTitre(titre, TFT_CYAN);
  else if (!fluxOK)         afficheTitre("Connexion...", TFT_DARKGREY);
}

void afficheHorloge(bool complet) {
  if (complet) tft.fillScreen(TFT_BLACK);
  time_t maintenant = time(nullptr);
  tft.setTextColor(TFT_RED, TFT_BLACK);
  if (maintenant < 1700000000) {          // heure pas encore reçue
    tft.setTextSize(2);
    tft.setCursor(0, 50);
    tft.print("Synchro heure...");
    return;
  }
  struct tm *t = localtime(&maintenant);
  char ligne[16];
  strftime(ligne, sizeof(ligne), "%H:%M:%S", t);
  tft.setTextSize(4);
  tft.setCursor(24, 20);
  tft.print(ligne);
  strftime(ligne, sizeof(ligne), "%d-%m-%Y", t);
  tft.setTextSize(3);
  tft.setCursor(30, 85);
  tft.print(ligne);
}

void afficheBatterie(bool complet) {
  if (complet) {
    tft.fillScreen(TFT_BLACK);
    tft.setTextSize(3);
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.setCursor(0, 0);
    tft.print("BATTERIE");
  }
  float v = tensionBatterie();
  tft.setTextSize(4);
  tft.setTextColor(TFT_RED, TFT_BLACK);
  tft.setCursor(0, 50);
  tft.printf("%.2f V ", v);
  tft.setTextSize(2);
  tft.setCursor(0, 105);
  if (v > 4.35) tft.print("Sur USB        ");
  else {
    int pct = constrain((int)((v - 3.3f) / (4.2f - 3.3f) * 100), 0, 100);
    tft.printf("Charge ~%3d %%  ", pct);
  }
}

void redessine() {
  switch (ecran) {
    case ECRAN_RADIO:    afficheRadio();        break;
    case ECRAN_HORLOGE:  afficheHorloge(true);  break;
    case ECRAN_BATTERIE: afficheBatterie(true); break;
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

void traiteTouche(uint32_t code) {
  // Touche maintenue : on ne répète que le volume
  if (code == T_REPET) {
    if ((derniereTouche == T_VOLP || derniereTouche == T_VOLM) &&
        millis() - tDerniereTouche > 150) {
      code = derniereTouche;
    } else return;
  } else {
    derniereTouche = code;
  }
  tDerniereTouche = millis();

  // N'importe quelle touche rallume l'écran
  if (!ecranAllume && code != T_MARCHE) allumeEcran(true);

  // Touches 0 à 9 : accès direct
  for (uint8_t k = 0; k < 10; k++) {
    if (code == TOUCHES_CHIFFRES[k]) {
      if (k < NB_STATIONS) changeStation(k);
      return;
    }
  }

  switch (code) {
    case T_MARCHE: allumeEcran(!ecranAllume); break;
    case T_MODE:   ecran = (ecran == ECRAN_BATTERIE) ? ECRAN_RADIO : ECRAN_BATTERIE; redessine(); break;
    case T_PLAY:   ecran = (ecran == ECRAN_HORLOGE)  ? ECRAN_RADIO : ECRAN_HORLOGE;  redessine(); break;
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

  pinMode(PIN_ADC_EN, OUTPUT);
  digitalWrite(PIN_ADC_EN, HIGH);

  tft.init();
  tft.setRotation(3);
  tft.fillScreen(TFT_BLACK);

  // Dernière station et dernier volume
  prefs.begin("radio", false);
  station = prefs.getUChar("station", 4);
  volume  = prefs.getUChar("volume", 9);
  if (station >= NB_STATIONS) station = 4;
  if (volume > 21) volume = 9;

  irrecv.enableIRIn();

  audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
  audio.setVolume(volume);

  afficheRadio();
  afficheTitre("Connexion WiFi...", TFT_DARKGREY);

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(SECRET_SSID, SECRET_PASS);

  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(200);

  if (WiFi.status() != WL_CONNECTED) {
    char msg[64];
    snprintf(msg, sizeof(msg), "Pas de WiFi\n%s", SECRET_SSID);
    afficheTitre(msg, TFT_ORANGE);
    Serial.printf("WiFi : echec (statut %d)\n", WiFi.status());
  }
  // La connexion au flux se fait dans loop() dès que le WiFi est là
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
    changeStation(station);
  }
  // WiFi perdu
  if (wifiOK && WiFi.status() != WL_CONNECTED) {
    wifiOK = false;
    fluxOK = false;
    if (ecran == ECRAN_RADIO) afficheTitre("WiFi perdu...", TFT_ORANGE);
  }

  // Station qui ne répond pas
  if (wifiOK && !fluxOK && !indispoAffiche && millis() - debutConnexion > 12000) {
    indispoAffiche = true;
    Serial.println("  station indisponible");
    if (ecran == ECRAN_RADIO) afficheTitre("Station\nindisponible", TFT_ORANGE);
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
    afficheTitre(titre, TFT_CYAN);
  }

  // Rafraîchissement horloge / batterie chaque seconde
  if (millis() - tRafraich >= 1000) {
    tRafraich = millis();
    if (ecran == ECRAN_HORLOGE)  afficheHorloge(false);
    if (ecran == ECRAN_BATTERIE) afficheBatterie(false);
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
}
void audio_showstreamtitle(const char *info) {
  Serial.print("streamtitle "); Serial.println(info);
  if (!info[0] || strstr(info, "HTTP/")) return;   // vide ou erreur serveur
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
