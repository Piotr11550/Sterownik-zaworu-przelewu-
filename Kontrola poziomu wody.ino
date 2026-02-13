#include <Wire.h>
#include <LiquidCrystal_I2C.h>

#include <avr/pgmspace.h>
#include <string.h>

// ===== LCD ===== 202
LiquidCrystal_I2C lcd(0x27, 20, 4);


/*
  26-01-2026 09:05
  Dodano obsługę napisów LCD z PROGMEM – oszczędność RAM i stabilniejsze działanie
*/

void lcdPrintPGM(const char* tekst)
{
  char buf[21];
  strcpy_P(buf, tekst);
  lcd.print(buf);
}

void lcdCenterPGM(byte line, const char* tekst)
{
  char buf[21];
  strcpy_P(buf, tekst);

  int len = strlen(buf);
  if (len > 20) len = 20;

  int start = (20 - len) / 2;

  lcd.setCursor(0, line);
  for (int i = 0; i < 20; i++) lcd.print(' ');

  lcd.setCursor(start, line);
  lcd.print(buf);
}

void lcdCenterDynamic(byte line, const char* t1, const char* t2, const char* t3)
{
  char buf[21];
  buf[0] = 0;

  // sklejanie fragmentów
  if (t1) strcat(buf, t1);
  if (t2) strcat(buf, t2);
  if (t3) strcat(buf, t3);

  int len = strlen(buf);
  if (len > 20) len = 20;

  int start = (20 - len) / 2;

  // czyścimy linię
  lcd.setCursor(0, line);
  for (int i = 0; i < 20; i++) lcd.print(' ');

  // drukujemy wyśrodkowany tekst
  lcd.setCursor(start, line);
  lcd.print(buf);
}

void lcdClearLine(byte line)
{
  lcd.setCursor(0, line);
  for (int i = 0; i < 20; i++) lcd.print(' ');
  lcd.setCursor(0, line);
}


// ===== WEJŚCIA =====
#define PIN_KRANCOWKA_ZAWORU     9

// ===== WYJŚCIA =====
#define PIN_OTW_ZAWOR    6
#define PIN_ZAM_ZAWOR    7
#define PIN_ODPOWIETRZ   8
#define PIN_POMPA        13

#define PIN_LED_STATUS   10   // miga
#define PIN_LED_OTW      11
#define PIN_LED_ZAM      12

// ===== CZASY (WSZYSTKO W JEDNYM MIEJSCU) =====
#define CZAS_MSG 5000   // wspólny czas wszystkich komunikatów LCD
#define CZAS_ODPOWIETRZANIA 10000   // D8 HIGH
#define ZWLOKA_ZAMYKANIA     5000   // od D8 HIGH do D7 HIGH
#define CZAS_ZAMYKANIA     10000   // jak długo D7 HIGH

#define MIGANIE_OKRES 1000

#define CZAS_OCZEKIWANIA      5000   // czas stabilnych warunków
#define IMPULS_ZAMYKANIA      3000   // czas trwania impulsu D7 HIGH

#define CZAS_OCZEKIWANIA_OTW   5000
#define IMPULS_OTWIERANIA      3000

const unsigned long CZAS_PODSWIETLENIA = 10000;   // 10 sekund, zmienisz jak chcesz


// ===== DEBOUNCING D9 =====
unsigned long tDebounce = 0;
const unsigned long DEBOUNCE_TIME = 30;   // 30 ms – stabilne i szybkie
bool stableState = HIGH;                  // krańcówka ma PULLUP
bool lastRawState = HIGH;


bool readDebouncedD9()
{
  bool raw = digitalRead(PIN_KRANCOWKA_ZAWORU);

  if (raw != lastRawState) {
    lastRawState = raw;
    tDebounce = millis();
  }

  if (millis() - tDebounce >= DEBOUNCE_TIME) {
    stableState = raw;
  }

  return stableState;
}



/******** KOMUNIKATY LCD – PROGMEM ********/
/*
  26-01-2026 09:25
  Optymalizacja PROGMEM – usunięcie zdublowanych tekstów
*/

const char txtKalibracja[] PROGMEM = "KALIBRACJA";
const char txtKalibracji[] PROGMEM = "KALIBRACJI";


const char txtZaworu[]     PROGMEM = "ZAWORU";
const char txtZawor[]      PROGMEM = "ZAWOR";

const char txtPrzelewu[]   PROGMEM = "PRZELEWU";
const char txtCzasu[]   PROGMEM = "CZASU";


const char txtOtwieranie[] PROGMEM = "OTWIERANIE";
const char txtOtwarty[]    PROGMEM = "OTWARTY";

const char txtKoniec[]     PROGMEM = "KONIEC";
const char txtZamykania[] PROGMEM = "ZAMYKANIA";

const char txtOdpnie[]      PROGMEM = "ODPOWIETRZANIE";
const char txtOdpnia[]      PROGMEM = "ODPOWIETRZANIA";

const char txtReaktor[]    PROGMEM = "REAKTORA CO2";
const char txtZamykany[] PROGMEM = "ZAMYKANY";

const char txtOdpZaw[]     PROGMEM = "ZAWOR ODP.";
const char txtZamkniety[]  PROGMEM = "ZAMKNIETY";

const char txtSprawdzanie[] PROGMEM = "SPRAWDZANIE";
const char txtPoziomuWody[] PROGMEM = "POZIOMU WODY";

const char txtFiltraAkwPompy[] PROGMEM = "AKW. FILTRA POMPY";

// ===== STANY =====

enum Stan {
  ST_START_LCD,
  ST_SPRAWDZ_KRANC,
  ST_INFO_OTWARTY,
  ST_KONIEC_KAL,
  ST_ODP_MSG,
  ST_ODP_OTW,
  ST_ZWLOKA_ZAM,
  ST_ZAMYKANIE,
  ST_ZAM_KONIEC,
  ST_SPRAWDZ_POZIOMY_START,
  ST_PANEL_POZIOMOW,
  ST_PANEL_DIAGNOSTYCZNY,
};

Stan stan = ST_START_LCD;

// ===== ZMIENNE =====
unsigned long tBlink = 0;
unsigned long tStan = 0;
bool ledState = false;
unsigned long tProces = 0;
bool poprzedniStanKranc = HIGH;
bool krancOdbity = false;
bool wyswietlonoOtwieranie = false;
bool pokazOtwieranie = false;
bool initZamKoniec = false;
unsigned long tWarStart = 0;
unsigned long tImpuls = 0;
bool warunkiAktywne = false;
bool impulsAktywny = false;
unsigned long tWarKomunikat = 0;
bool pokazKomZamykania = true;
unsigned long tPanelRefresh = 0;
bool przyciskPoprzedni = HIGH;
unsigned long tPrzyciskStart = 0;
bool trybDiagnostyczny = false;
unsigned long tPodswietlenie = 0;
bool lcdPodswietlone = false;
bool poprzedniA0 = HIGH;
unsigned long tWarStartOtw = 0;
unsigned long tImpulsOtw = 0;
bool warunkiAktywneOtw = false;
bool impulsAktywnyOtw = false;
// Liczniki impulsów otwierania i zamykania
unsigned long licznikImpOtw = 0;
unsigned long licznikImpZam = 0;
bool stanA0_global = HIGH;

// Do wykrywania zboczy impulsów
bool poprzedniD11 = LOW;
bool poprzedniD7  = LOW;

// Czas pracy kontrolera
unsigned long startCzasPracy = 0;

bool warunkiZamykania()
{
  return (digitalRead(PIN_LED_ZAM) == LOW &&   // D12 LED ZAM ZAW
          digitalRead(5) == LOW &&             // D5 WYS POZ FILTR
          digitalRead(2) == LOW &&             // D2 MAX POZ FIKTR
          digitalRead(3) == LOW &&            // D3 NIS POZ AKW
          digitalRead(4) == HIGH &&            // D4 NIS POZ POMPA
          digitalRead(A2) == HIGH);            // A2 MIN POZ POMPA
}

bool warunkiOtwierania()
{
    bool d11 = (digitalRead(11) == LOW);                //D11 LED OTW ZAW
    bool d7  = (digitalRead(PIN_ZAM_ZAWOR) == LOW);     //D7 ZAM ZAW PRZE
    bool a2  = (digitalRead(A2) == LOW);				//A2 MIN POZ POMPY
    bool d2  = (digitalRead(2) == HIGH);				//D2 MAX POZ FILTRA

    return (d11 && d7 && (a2 || d2));
}

void stanWarunkowyZamykania()
{
  // 1. Warunki nie są spełnione → reset
  if (!warunkiZamykania()) {
    warunkiAktywne = false;
    impulsAktywny = false;
    digitalWrite(PIN_ZAM_ZAWOR, LOW);   // D7 LOW
    return;
  }

  // 2. Warunki pojawiły się po raz pierwszy
  if (!warunkiAktywne) {
    warunkiAktywne = true;
    tWarStart = millis();
    return;
  }

  // 3. Warunki spełnione, ale czekamy CZAS_OCZEKIWANIA
  if (!impulsAktywny && millis() - tWarStart < CZAS_OCZEKIWANIA) {
    return;
  }

  // 4. Start impulsu zamykania
  if (!impulsAktywny) {
    impulsAktywny = true;
    tImpuls = millis();
    digitalWrite(PIN_ZAM_ZAWOR, HIGH);   // D7 HIGH
    return;
  }

  // 5. Koniec impulsu
  if (millis() - tImpuls >= IMPULS_ZAMYKANIA) {
    digitalWrite(PIN_ZAM_ZAWOR, LOW);    // D7 LOW
    impulsAktywny = false;
    warunkiAktywne = false;
  }
}

void stanWarunkowyOtwierania()
{
    // 1. Warunki nie są spełnione → reset
    if (!warunkiOtwierania()) {
        warunkiAktywneOtw = false;
        impulsAktywnyOtw = false;
        digitalWrite(PIN_OTW_ZAWOR, LOW);   // D11 LOW
        return;
    }

    // 2. Warunki pojawiły się po raz pierwszy
    if (!warunkiAktywneOtw) {
        warunkiAktywneOtw = true;
        tWarStartOtw = millis();
        return;
    }

    // 3. Warunki spełnione, ale czekamy CZAS_OCZEKIWANIA_OTW
    if (!impulsAktywnyOtw && millis() - tWarStartOtw < CZAS_OCZEKIWANIA_OTW) {
        return;
    }

    // 4. Start impulsu otwierania
    if (!impulsAktywnyOtw) {
        impulsAktywnyOtw = true;
        tImpulsOtw = millis();
        digitalWrite(PIN_OTW_ZAWOR, HIGH);   // D11 HIGH
        return;
    }

    // 5. Koniec impulsu
    if (millis() - tImpulsOtw >= IMPULS_OTWIERANIA) {
        digitalWrite(PIN_OTW_ZAWOR, LOW);    // D11 LOW
        impulsAktywnyOtw = false;
        warunkiAktywneOtw = false;
    }
}

void obslugaPrzyciskuA0()
{
    static bool juzPrzelaczono = false;
    bool przycisk = stanA0_global;

    if (przyciskPoprzedni == HIGH && przycisk == LOW) {
        tPrzyciskStart = millis();
        juzPrzelaczono = false;
    }

    if (przycisk == LOW && !juzPrzelaczono) {
        if (millis() - tPrzyciskStart >= 2000) {

            trybDiagnostyczny = !trybDiagnostyczny;
            juzPrzelaczono = true;

            if (trybDiagnostyczny)
                ::stan = ST_PANEL_DIAGNOSTYCZNY;
            else
                ::stan = ST_PANEL_POZIOMOW;

            lcd.clear();
        }
    }

    if (przycisk == HIGH) {
        tPrzyciskStart = 0;
        juzPrzelaczono = false;
    }

    przyciskPoprzedni = przycisk;
}

void obslugaPodswietleniaLCD()
{
	bool stanA0 = stanA0_global;
    // wykrycie zbocza HIGH -> LOW
    if (poprzedniA0 == HIGH && stanA0 == LOW) {
        lcdPodswietlone = true;
        tPodswietlenie = millis();
        lcd.backlight();   // włącz podświetlenie
    }

    // wyłączenie po czasie
    if (lcdPodswietlone && millis() - tPodswietlenie >= CZAS_PODSWIETLENIA) {
        lcd.noBacklight();
        lcdPodswietlone = false;
    }

    poprzedniA0 = stanA0;
}


void setup() {

  pinMode(5, INPUT_PULLUP);  // WYS_POZ_FILTR
  pinMode(2, INPUT_PULLUP);  // MAX_POZ_FILTR
  pinMode(3, INPUT_PULLUP);  // NIS_POZ_AKW
  pinMode(4, INPUT_PULLUP);  // NIS_POZ_POMPA
  pinMode(A2, INPUT_PULLUP);        // MIN_POZ_POMPY – teraz cyfrowo
  pinMode(A0, INPUT_PULLUP);        // PRZYCISK – teraz cyfrowo

  pinMode(PIN_KRANCOWKA_ZAWORU, INPUT_PULLUP);

  pinMode(PIN_OTW_ZAWOR, OUTPUT);
  pinMode(PIN_ZAM_ZAWOR, OUTPUT);
  pinMode(PIN_ODPOWIETRZ, OUTPUT);
  pinMode(PIN_POMPA, OUTPUT);

  pinMode(PIN_LED_STATUS, OUTPUT);
  pinMode(PIN_LED_OTW, OUTPUT);
  pinMode(PIN_LED_ZAM, OUTPUT);

  // wszystko LOW
  digitalWrite(PIN_OTW_ZAWOR, LOW);
  digitalWrite(PIN_ZAM_ZAWOR, LOW);
  digitalWrite(PIN_ODPOWIETRZ, LOW);
  digitalWrite(PIN_POMPA, LOW);

  digitalWrite(PIN_LED_STATUS, LOW);
  digitalWrite(PIN_LED_OTW, LOW);
  digitalWrite(PIN_LED_ZAM, LOW);

  lcd.init();
  lcd.backlight();
  lcd.clear();

  lcdCenterPGM(0, txtKalibracja);
  lcdCenterPGM(1, txtZaworu);
  lcdCenterPGM(2, txtPrzelewu);

  tStan = millis();
  startCzasPracy = millis();
}

void zliczanieImpulsow()
{
    bool d11 = digitalRead(PIN_OTW_ZAWOR);   // HIGH = impuls otwierania
    bool d7  = digitalRead(PIN_ZAM_ZAWOR);   // HIGH = impuls zamykania

    // Zbocze narastające na D11 → impuls otwierania
    if (poprzedniD11 == LOW && d11 == HIGH) {
        licznikImpOtw++;
    }

    // Zbocze narastające na D7 → impuls zamykania
    if (poprzedniD7 == LOW && d7 == HIGH) {
        licznikImpZam++;
    }

    poprzedniD11 = d11;
    poprzedniD7  = d7;
}

void loop() {

    stanA0_global = digitalRead(A0);

    obslugaPrzyciskuA0();   // <<< DODAJ

  	zliczanieImpulsow();

    obslugaPodswietleniaLCD();   // działa zawsze

  // ===== miganie D10 =====
  if (millis() - tBlink >= MIGANIE_OKRES) {
    tBlink = millis();
    ledState = !ledState;
    digitalWrite(PIN_LED_STATUS, ledState);
  }

  switch(stan) {

    case ST_START_LCD:
      if (millis() - tStan >= CZAS_MSG) {
        lcd.clear();
        stan = ST_SPRAWDZ_KRANC;
      }
    break;

    case ST_SPRAWDZ_KRANC:
      if (readDebouncedD9() == HIGH) {
        digitalWrite(PIN_OTW_ZAWOR, HIGH);
        if (!pokazOtwieranie) {
          char a[21], b[21];
          strcpy_P(a, txtOtwieranie);
          strcpy_P(b, txtZaworu);
          lcdCenterDynamic(0, a, " ", b);
          lcdCenterPGM(1, txtPrzelewu);
          pokazOtwieranie = true;
        }
      } else {
        pokazOtwieranie = false;
        digitalWrite(PIN_OTW_ZAWOR, LOW);
        digitalWrite(PIN_LED_OTW, HIGH);

        char a[21], b[21], c[21];
        strcpy_P(a, txtZawor);
        strcpy_P(b, txtPrzelewu);
        strcpy_P(c, txtOtwarty);

        lcdCenterDynamic(0, a, " ", b);
        lcdCenterPGM(1, txtOtwarty);

        tStan = millis();
        stan = ST_INFO_OTWARTY;
      }
    break;

    case ST_INFO_OTWARTY:
      if (millis() - tStan >= CZAS_MSG) {
        char a[21], b[21], c[21], d[21];
        strcpy_P(a, txtKoniec);
        strcpy_P(b, txtKalibracji);
        lcdCenterDynamic(0, a, " ", b);

        strcpy_P(c, txtZaworu);
        strcpy_P(d, txtPrzelewu);
        lcdCenterDynamic(1, c, " ", d);

        tStan = millis();
        stan = ST_KONIEC_KAL;
      }
    break;

    case ST_KONIEC_KAL:
      if (millis() - tStan >= CZAS_MSG) {
        lcdCenterPGM(0, txtOdpnie);
        lcdCenterPGM(1, txtReaktor);
        tStan = millis();
        stan = ST_ODP_MSG;
      }
    break;

    case ST_ODP_MSG:
      if (millis() - tStan >= CZAS_MSG) {
        char a[21], b[21];
        strcpy_P(a, txtOtwarty);
        strcpy_P(b, txtZawor);
        lcdCenterDynamic(0, a, " ", b);
        lcdCenterPGM(1, txtOdpnia);

        digitalWrite(PIN_ODPOWIETRZ, HIGH);
        tProces = millis();
        stan = ST_ODP_OTW;
      }
    break;

    case ST_ODP_OTW:
      if (millis() - tProces >= ZWLOKA_ZAMYKANIA) {
        char a[21], b[21];
        strcpy_P(a, txtZawor);
        strcpy_P(b, txtPrzelewu);
        lcdCenterDynamic(0, a, " ", b);
        lcdCenterPGM(1, txtZamykany);

        digitalWrite(PIN_ZAM_ZAWOR, HIGH);

        krancOdbity = false;
        poprzedniStanKranc = readDebouncedD9();
        stan = ST_ZAMYKANIE;
      }

      if (millis() - tProces >= CZAS_ODPOWIETRZANIA) {
        digitalWrite(PIN_ODPOWIETRZ, LOW);
      }
    break;

    case ST_ZAMYKANIE: {
      bool aktualnyStan = readDebouncedD9();

      if (!krancOdbity && aktualnyStan == HIGH) {
        krancOdbity = true;
        digitalWrite(PIN_LED_OTW, LOW);
      }

      if (krancOdbity && aktualnyStan == LOW) {
        digitalWrite(PIN_ZAM_ZAWOR, LOW);
        digitalWrite(PIN_LED_ZAM, HIGH);
        digitalWrite(PIN_ODPOWIETRZ, LOW);  // *** NOWE – D8 LOW przy poprawnym zamknięciu ***

        char a[21], b[21], c[21], d[21];
        strcpy_P(a, txtKoniec);
        strcpy_P(b, txtZamykania);
        lcdCenterDynamic(0, a, " ", b);

        strcpy_P(c, txtZaworu);
        strcpy_P(d, txtPrzelewu);
        lcdCenterDynamic(1, c, " ", d);

        stan = ST_ZAM_KONIEC;
      }

      if (millis() - tProces >= CZAS_ZAMYKANIA) {
        digitalWrite(PIN_ZAM_ZAWOR, LOW);
        digitalWrite(PIN_ODPOWIETRZ, LOW);

        if (!krancOdbity || aktualnyStan == HIGH) {
          digitalWrite(PIN_LED_ZAM, LOW);

          char a[21], b[21], c[21], d[21];
          strcpy_P(a, txtKoniec);
          strcpy_P(b, txtCzasu);
          lcdCenterDynamic(0, a, " ", b);

          strcpy_P(c, txtZamykania);
          strcpy_P(d, txtZaworu);
          lcdCenterDynamic(1, c, " ", d);

          lcdCenterPGM(2, txtPrzelewu);
        }

        stan = ST_ZAM_KONIEC;
      }
    }
    break;

    case ST_ZAM_KONIEC:
      if (!initZamKoniec) {
        lcd.clear();
        lcdCenterPGM(0, txtSprawdzanie);
        lcdCenterPGM(1, txtPoziomuWody);
        tStan = millis();
        initZamKoniec = true;
      }
      else if (millis() - tStan >= CZAS_MSG) {
        initZamKoniec = false;
        stan = ST_SPRAWDZ_POZIOMY_START;
      }
    break;

    case ST_SPRAWDZ_POZIOMY_START:
      if (millis() - tStan >= CZAS_MSG) {
        lcd.clear();
        stan = ST_PANEL_POZIOMOW;
      }
    break;

    case ST_PANEL_POZIOMOW:

// odświeżanie panelu co 300 ms
if (millis() - tPanelRefresh >= 300) {
    tPanelRefresh = millis();

    // === LINIA 1 ===
    lcdClearLine(0);
    lcd.setCursor(0,0);
    lcd.print("POZ.W.FILTRA ");
    if (digitalRead(2) == HIGH) lcd.print("MAKSYM.");
    else if (digitalRead(5) == HIGH) lcd.print("WYSOKI");
    else lcd.print("NISKI");

    // === LINIA 2 ===
    lcdClearLine(1);
    lcd.setCursor(0,1);
    lcd.print("POZ.AKWARIUM ");
    if (digitalRead(3) == HIGH) lcd.print("NISKI");
    else lcd.print("OK");

    // === LINIA 3 ===
    lcdClearLine(2);
    lcd.setCursor(0,2);
    lcd.print("POZ.POMPY ");
    if (digitalRead(A2) == LOW) lcd.print("MINIMALNY");
    else if (digitalRead(4) == HIGH) lcd.print("NISKI");
    else lcd.print("OK");

    // === LINIA 4 — NOWY KOMUNIKAT ===
lcdClearLine(3);
lcd.setCursor(0,3);

// 1. Warunki zamykania → odliczanie
if (warunkiZamykania()) {

    unsigned long czasDoZam = CZAS_OCZEKIWANIA - (millis() - tWarStart);
    if ((long)czasDoZam < 0) czasDoZam = 0;

    int sek = czasDoZam / 1000;
    int min = sek / 60;
    sek %= 60;

    lcd.print("ZAMYKANIE ZA ");
    if (min < 10) lcd.print("0");
    lcd.print(min);
    lcd.print(":");
    if (sek < 10) lcd.print("0");
    lcd.print(sek);
}

// 2. Warunki otwierania → odliczanie
else if (warunkiOtwierania()) {

    unsigned long czasDoOtw = CZAS_OCZEKIWANIA_OTW - (millis() - tWarStartOtw);
    if ((long)czasDoOtw < 0) czasDoOtw = 0;

    int sek = czasDoOtw / 1000;
    int min = sek / 60;
    sek %= 60;

    lcd.print("OTWIERANIE ZA ");
    if (min < 10) lcd.print("0");
    lcd.print(min);
    lcd.print(":");
    if (sek < 10) lcd.print("0");
    lcd.print(sek);
}

// 3. Brak warunków → komunikaty naprzemienne
else {

    if (millis() - tWarKomunikat >= 3000) {
        tWarKomunikat = millis();
        pokazKomZamykania = !pokazKomZamykania;
    }

    if (pokazKomZamykania) lcd.print("SPR. WAR. ZAMYKANIA");
    else lcd.print("SPR. WAR. OTWIERANIA");
}
}



// logika warunkowego zamykania działa w tle
		stanWarunkowyZamykania();

        stanWarunkowyOtwierania();

      // obsługa długiego przycisku
obslugaPrzyciskuA0();
      break;

      case ST_PANEL_DIAGNOSTYCZNY:

    // === LINIA 1 ===
    lcdClearLine(0);
    lcd.setCursor(0,0);
    lcd.print("ZLICZONE IMPULSY");

    // === LINIA 2 ===
    lcdClearLine(1);
    lcd.setCursor(0,1);
    lcd.print("IMPULSY OTW. - ");
    if (licznikImpOtw < 1000) lcd.print("0");
    if (licznikImpOtw < 100)  lcd.print("0");
    if (licznikImpOtw < 10)   lcd.print("0");
    lcd.print(licznikImpOtw);

    // === LINIA 3 ===
    lcdClearLine(2);
    lcd.setCursor(0,2);
    lcd.print("IMPULSY ZAM. - ");
    if (licznikImpZam < 1000) lcd.print("0");
    if (licznikImpZam < 100)  lcd.print("0");
    if (licznikImpZam < 10)   lcd.print("0");
    lcd.print(licznikImpZam);

    // === LINIA 4 — CZAS PRACY ===
    lcdClearLine(3);
    lcd.setCursor(0,3);

    unsigned long czas = (millis() - startCzasPracy) / 1000; // sekundy
    unsigned long dni   = czas / 86400;
    czas %= 86400;
    unsigned long godz  = czas / 3600;
    czas %= 3600;
    unsigned long min   = czas / 60;

    lcd.print("CZAS PRACY ");
    lcd.print(dni);
    lcd.print(":");
    if (godz < 10) lcd.print("0");
    lcd.print(godz);
    lcd.print(":");
    if (min < 10) lcd.print("0");
    lcd.print(min);

    // obsługa długiego przycisku
    obslugaPrzyciskuA0();

    if (!trybDiagnostyczny) {
        stan = ST_PANEL_POZIOMOW;
    }

break;

  } // koniec switch
}