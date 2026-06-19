#include <Arduino.h>
#include <FastLED.h>
#include <M5_STHS34PF80.h>
#include <Wire.h>
#include <assert.h>

/**
 * @brief Domyślna konfiguracja czasu działania świateł.
 *
 * Makra RG_* mogą zostać nadpisane z poziomu platformio.ini przez build_flags,
 * np. -DRG_GREEN_MIN_MS=3000UL. Pozwala to zmieniać zachowanie programu bez
 * modyfikowania kodu automatu stanów.
 */
#ifndef RG_GREEN_MIN_MS
#define RG_GREEN_MIN_MS 4000UL
#endif

#ifndef RG_GREEN_MAX_MS
#define RG_GREEN_MAX_MS 9000UL
#endif

#ifndef RG_RED_MIN_MS
#define RG_RED_MIN_MS 4000UL
#endif

#ifndef RG_RED_MAX_MS
#define RG_RED_MAX_MS 9000UL
#endif

#ifndef RG_TRANSITION_MS
#define RG_TRANSITION_MS 500UL
#endif

#ifndef RG_PENALTY_GREEN_MS
#define RG_PENALTY_GREEN_MS 3000UL
#endif

#ifndef RG_TMOS_MOTION_THRESHOLD
#define RG_TMOS_MOTION_THRESHOLD 60
#endif

static const uint8_t kLedPin = 27U;
static const uint8_t kLedCount = 25U;
static const uint8_t kPirSignalPin = 32U;
static const uint8_t kGroveSdaPin = 26U;
static const uint8_t kGroveSclPin = 32U;

/**
 * @brief Stałe sprzętowe oraz przepisana konfiguracja czasów pracy programu.
 *
 * Sekcja zawiera mapowanie pinów ATOM Matrix/Grove, zakresy losowania czasów,
 * parametry migania ostrzegawczego oraz próg detekcji ruchu dla czujnika TMOS.
 */
static const uint32_t kGreenMinMs = RG_GREEN_MIN_MS;
static const uint32_t kGreenMaxMs = RG_GREEN_MAX_MS;
static const uint32_t kRedMinMs = RG_RED_MIN_MS;
static const uint32_t kRedMaxMs = RG_RED_MAX_MS;
static const uint32_t kTransitionMs = RG_TRANSITION_MS;
static const uint32_t kPenaltyGreenMs = RG_PENALTY_GREEN_MS;
static const uint32_t kYellowBlinkTotalMs = 2000UL;
static const uint8_t kYellowBlinkCount = 3U;
static const uint8_t kBrightness = 20U;
static const int16_t kTmosMotionThreshold = RG_TMOS_MOTION_THRESHOLD;

enum LightState {
    LIGHT_GREEN,
    LIGHT_RED,
    LIGHT_TRANSITION
};

/**
 * @brief Typ aktywnego czujnika ruchu wybrany podczas inicjalizacji.
 *
 * Program najpierw sprawdza obecność TMOS na magistrali I2C. Jeśli czujnik
 * odpowiada i przejdzie inicjalizację, wykorzystywany jest TMOS. W przeciwnym
 * razie program konfiguruje klasyczny PIR z wyjściem cyfrowym.
 */
enum MotionSensor {
    SENSOR_DIGITAL_PIR,
    SENSOR_TMOS_PIR
};

static CRGB g_leds[kLedCount];
static LightState g_state = LIGHT_GREEN;
static LightState g_next_state = LIGHT_RED;
static MotionSensor g_motion_sensor = SENSOR_DIGITAL_PIR;
static uint32_t g_state_started_ms = 0UL;
static uint32_t g_state_duration_ms = 0UL;
static uint32_t g_after_transition_duration_ms = 0UL;
static CRGB g_from_color = CRGB::Black;
static CRGB g_to_color = CRGB::Green;
static M5_STHS34PF80 g_tmos;
static bool g_tmos_ready = false;

/**
 * @brief Losuje czas trwania stanu w podanym zakresie.
 *
 * Metoda wykonuje losowanie czasu w milisekundach w celu nadania zmiennej,
 * nieprzewidywalnej długości fazie zielonej lub czerwonej.
 *
 * @param min_ms Minimalny czas trwania stanu w milisekundach.
 * @param max_ms Maksymalny czas trwania stanu w milisekundach.
 * @return Wylosowany czas z przedziału domkniętego [min_ms, max_ms].
 */
static uint32_t randomDuration(uint32_t min_ms, uint32_t max_ms) {
    assert(min_ms > 0UL);
    assert(max_ms >= min_ms);
    return random(min_ms, max_ms + 1UL);
}

/**
 * @brief Interpoluje kolor pomiędzy dwoma wartościami RGB.
 *
 * Metoda wykonuje liniowe mieszanie kolorów w celu płynnego przejścia pomiędzy
 * światłem zielonym i czerwonym w czasie zdefiniowanym przez kTransitionMs.
 *
 * @param from_color Kolor początkowy przejścia.
 * @param to_color Kolor docelowy przejścia.
 * @param amount Pozycja interpolacji w zakresie 0..255.
 * @return Kolor pośredni wyliczony przez bibliotekę FastLED.
 */
static CRGB lerpColor(CRGB from_color, CRGB to_color, uint8_t amount) {
    assert(kLedCount == 25U);
    assert(kBrightness <= 100U);
    return blend(from_color, to_color, amount);
}

/**
 * @brief Aktualizuje całą matrycę LED jednym kolorem.
 *
 * Metoda ustawia ten sam kolor na wszystkich diodach WS2812 w celu zachowania
 * jednolitego wyglądu sygnalizacji świetlnej.
 *
 * @param color Kolor, który ma zostać wyświetlony na wszystkich diodach.
 */
static void showAll(CRGB color) {
    assert(kLedCount > 0U);
    assert(kLedCount <= 25U);
    fill_solid(g_leds, kLedCount, color);
    FastLED.show();
}

/**
 * @brief Ustawia bieżący stan automatu świateł.
 *
 * Metoda zapisuje nowy stan, czas jego rozpoczęcia oraz planowany czas trwania
 * w celu późniejszego sterowania przejściami w funkcji loop().
 *
 * @param state Stan, który ma zostać aktywowany.
 * @param duration_ms Czas obowiązywania stanu w milisekundach.
 */
static void setState(LightState state, uint32_t duration_ms) {
    assert(duration_ms > 0UL);
    assert(state == LIGHT_GREEN || state == LIGHT_RED || state == LIGHT_TRANSITION);
    g_state = state;
    g_state_started_ms = millis();
    g_state_duration_ms = duration_ms;
}

/**
 * @brief Rozpoczyna płynne przejście do wskazanego światła.
 *
 * Metoda zapisuje kolor początkowy, kolor docelowy i czas docelowego stanu
 * w celu obsłużenia przejścia przez handleTransition().
 *
 * @param target_state Docelowy stan światła po zakończeniu przejścia.
 * @param target_duration_ms Czas trwania docelowego stanu po przejściu.
 */
static void startTransition(LightState target_state, uint32_t target_duration_ms) {
    assert(target_duration_ms > 0UL);
    assert(target_state == LIGHT_GREEN || target_state == LIGHT_RED);
    g_from_color = (g_state == LIGHT_GREEN) ? CRGB::Green : CRGB::Red;
    g_to_color = (target_state == LIGHT_GREEN) ? CRGB::Green : CRGB::Red;
    g_next_state = target_state;
    g_after_transition_duration_ms = target_duration_ms;
    setState(LIGHT_TRANSITION, kTransitionMs);
}

/**
 * @brief Uruchamia fazę zielonego światła.
 *
 * Metoda losuje czas zielonego światła i wymusza dolny limit czasu w celu
 * zapewnienia minimum kPenaltyGreenMs po wykryciu ruchu na czerwonym.
 *
 * @param min_duration_ms Minimalny dopuszczalny czas zielonego światła.
 */
static void startGreen(uint32_t min_duration_ms) {
    const uint32_t random_ms = randomDuration(kGreenMinMs, kGreenMaxMs);
    assert(min_duration_ms > 0UL);
    assert(random_ms >= kGreenMinMs);
    const uint32_t duration_ms = (random_ms < min_duration_ms) ? min_duration_ms : random_ms;
    startTransition(LIGHT_GREEN, duration_ms);
}

/**
 * @brief Uruchamia fazę czerwonego światła.
 *
 * Metoda losuje czas czerwonego światła z konfiguracji w celu utrzymania
 * podstawowego cyklu pracy urządzenia.
 */
static void startRed(void) {
    const uint32_t duration_ms = randomDuration(kRedMinMs, kRedMaxMs);
    assert(duration_ms >= kRedMinMs);
    assert(duration_ms <= kRedMaxMs);
    startTransition(LIGHT_RED, duration_ms);
}

/**
 * @brief Sprawdza stan klasycznego czujnika PIR.
 *
 * Metoda odczytuje cyfrowy pin modułu PIR w celu wykrycia sygnału ruchu
 * zgłaszanego przez czujnik podłączony do portu Grove.
 *
 * @return true, jeśli pin PIR ma stan wysoki; false w przeciwnym razie.
 */
static bool digitalPirDetected(void) {
    const int value = digitalRead(kPirSignalPin);
    assert(value == LOW || value == HIGH);
    assert(kPirSignalPin < 40U);
    return value == HIGH;
}

/**
 * @brief Sprawdza stan czujnika TMOS STHS34PF80.
 *
 * Metoda odczytuje wartość ruchu z czujnika TMOS w celu wykrycia obecności lub
 * ruchu bez korzystania z cyfrowego wejścia PIR.
 *
 * @return true, jeśli TMOS jest gotowy, odczyt się udał i wartość ruchu
 * przekracza skonfigurowany próg; false w przeciwnym razie.
 */
static bool tmosPirDetected(void) {
    int16_t motion = 0;
    const int32_t result = g_tmos.getMotionValue(&motion);
    assert(kTmosMotionThreshold > 0);
    assert(kGroveSdaPin != kGroveSclPin);
    return g_tmos_ready && result == 0 && motion >= kTmosMotionThreshold;
}

/**
 * @brief Wykonuje detekcję ruchu przez aktywny czujnik.
 *
 * Metoda wybiera właściwy backend pomiarowy w celu ukrycia różnic pomiędzy
 * TMOS po I2C oraz klasycznym PIR z wyjściem cyfrowym.
 *
 * @return true, jeśli aktywny czujnik zgłasza ruch; false w przeciwnym razie.
 */
static bool motionDetected(void) {
    assert(g_motion_sensor == SENSOR_DIGITAL_PIR || g_motion_sensor == SENSOR_TMOS_PIR);
    assert(kPirSignalPin < 40U);
    return (g_motion_sensor == SENSOR_TMOS_PIR) ? tmosPirDetected() : digitalPirDetected();
}

/**
 * @brief Sygnalizuje naruszenie czerwonego światła.
 *
 * Metoda wykonuje trzy żółte mignięcia w czasie kYellowBlinkTotalMs w celu
 * pokazania, że ruch został wykryty podczas fazy czerwonej.
 */
static void blinkPenalty(void) {
    const uint32_t segment_ms = kYellowBlinkTotalMs / (kYellowBlinkCount * 2UL);
    assert(segment_ms > 0UL);
    assert(kYellowBlinkCount == 3U);
    for (uint8_t index = 0U; index < kYellowBlinkCount; ++index) {
        showAll(CRGB::Yellow);
        delay(segment_ms);
        showAll(CRGB::Black);
        delay(segment_ms);
    }
}

/**
 * @brief Obsługuje stan płynnego przejścia między kolorami.
 *
 * Metoda wylicza postęp przejścia na podstawie czasu od startu stanu w celu
 * płynnego mieszania koloru początkowego z docelowym. Po zakończeniu przejścia
 * aktywuje stan zapisany w g_next_state.
 *
 * @param elapsed_ms Czas, który upłynął od rozpoczęcia stanu przejściowego.
 */
static void handleTransition(uint32_t elapsed_ms) {
    assert(g_state == LIGHT_TRANSITION);
    assert(kTransitionMs > 0UL);
    if (elapsed_ms >= kTransitionMs) {
        setState(g_next_state, g_after_transition_duration_ms);
        showAll(g_to_color);
        return;
    }
    const uint8_t amount = static_cast<uint8_t>((elapsed_ms * 255UL) / kTransitionMs);
    showAll(lerpColor(g_from_color, g_to_color, amount));
}

/**
 * @brief Obsługuje fazę zielonego światła.
 *
 * Metoda utrzymuje matrycę w kolorze zielonym w celu realizacji bezpiecznej
 * fazy ruchu. Po upływie zaplanowanego czasu rozpoczyna przejście do czerwieni.
 *
 * @param elapsed_ms Czas, który upłynął od rozpoczęcia zielonego światła.
 */
static void handleGreen(uint32_t elapsed_ms) {
    assert(g_state == LIGHT_GREEN);
    assert(g_state_duration_ms > 0UL);
    showAll(CRGB::Green);
    if (elapsed_ms >= g_state_duration_ms) {
        startRed();
    }
}

/**
 * @brief Obsługuje fazę czerwonego światła.
 *
 * Metoda utrzymuje matrycę w kolorze czerwonym i sprawdza czujnik ruchu w celu
 * wykrycia naruszenia. Wykryty ruch uruchamia sygnał żółty i wymusza powrót do
 * zielonego na co najmniej kPenaltyGreenMs.
 *
 * @param elapsed_ms Czas, który upłynął od rozpoczęcia czerwonego światła.
 */
static void handleRed(uint32_t elapsed_ms) {
    assert(g_state == LIGHT_RED);
    assert(g_state_duration_ms > 0UL);
    showAll(CRGB::Red);
    if (motionDetected()) {
        blinkPenalty();
        startGreen(kPenaltyGreenMs);
    } else if (elapsed_ms >= g_state_duration_ms) {
        startGreen(kGreenMinMs);
    }
}

/**
 * @brief Sprawdza odpowiedź urządzenia na magistrali I2C.
 *
 * Metoda wykonuje krótką transmisję adresową w celu ustalenia, czy na porcie
 * Grove znajduje się czujnik TMOS o oczekiwanym adresie.
 *
 * @param address Siedmiobitowy adres I2C sprawdzanego urządzenia.
 * @return true, jeśli urządzenie potwierdziło adres; false w przeciwnym razie.
 */
static bool i2cDeviceExists(uint8_t address) {
    assert(address > 0U);
    assert(address < 128U);
    Wire.beginTransmission(address);
    return Wire.endTransmission() == 0U;
}

/**
 * @brief Inicjalizuje i wybiera aktywny czujnik ruchu.
 *
 * Metoda uruchamia magistralę I2C, wykrywa TMOS i próbuje go zainicjalizować
 * w celu użycia dokładniejszego czujnika, jeśli jest podłączony. Gdy TMOS nie
 * odpowiada albo inicjalizacja się nie powiedzie, metoda konfiguruje wejście
 * cyfrowe dla klasycznego PIR.
 */
static void setupMotionSensor(void) {
    assert(kGroveSdaPin == 26U);
    assert(kGroveSclPin == 32U);
    Wire.begin(kGroveSdaPin, kGroveSclPin);
    if (i2cDeviceExists(STHS34PF80_I2C_ADDRESS)) {
        g_tmos_ready = g_tmos.begin(&Wire, STHS34PF80_I2C_ADDRESS, kGroveSdaPin, kGroveSclPin);
        if (g_tmos_ready) {
            const int32_t init_result = g_tmos.init();
            g_tmos_ready = init_result == 0;
        }
    }
    if (g_tmos_ready) {
        g_motion_sensor = SENSOR_TMOS_PIR;
    } else {
        g_motion_sensor = SENSOR_DIGITAL_PIR;
        pinMode(kPirSignalPin, INPUT);
    }
}

/**
 * @brief Inicjalizuje urządzenie po starcie mikrokontrolera.
 *
 * Metoda przygotowuje port szeregowy, generator losowy, sterownik WS2812,
 * aktywny czujnik ruchu oraz początkowy stan zielonego światła.
 */
void setup() {
    Serial.begin(115200);
    randomSeed(esp_random());
    FastLED.addLeds<WS2812, kLedPin, GRB>(g_leds, kLedCount);
    FastLED.setBrightness(kBrightness);
    setupMotionSensor();
    setState(LIGHT_GREEN, randomDuration(kGreenMinMs, kGreenMaxMs));
    showAll(CRGB::Green);
}

/**
 * @brief Wykonuje główną pętlę automatu świateł.
 *
 * Metoda oblicza czas trwania aktualnego stanu i deleguje obsługę do funkcji
 * właściwej dla zielonego, czerwonego albo przejściowego stanu matrycy.
 */
void loop() {
    const uint32_t now_ms = millis();
    const uint32_t elapsed_ms = now_ms - g_state_started_ms;
    if (g_state == LIGHT_TRANSITION) {
        handleTransition(elapsed_ms);
    } else if (g_state == LIGHT_GREEN) {
        handleGreen(elapsed_ms);
    } else {
        handleRed(elapsed_ms);
    }
    delay(20U);
}
