#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>
#include <string.h>

#include "space_animations.h"
#include "winter_frame.h"

constexpr uint8_t SDA_PIN = 8;
constexpr uint8_t SCL_PIN = 9;
constexpr uint8_t SCREEN_ADDR = 0x3C;
constexpr int SCREEN_WIDTH = 128;
constexpr int SCREEN_HEIGHT = 64;

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

constexpr uint32_t SHIFT_INTERVAL_MS = 2UL * 60UL * 1000UL;
constexpr uint32_t REST_INTERVAL_MS = 30UL * 60UL * 1000UL;
constexpr uint32_t REST_DURATION_MS = 10000UL;
constexpr uint32_t SCENE_DURATION_MS = 20000UL;
constexpr uint32_t TRANSITION_DURATION_MS = 1200UL;
constexpr uint8_t SHIFT_COUNT = 8;
constexpr uint8_t SNOWFLAKE_COUNT = 28;
constexpr uint8_t SCENE_COUNT = SPACE_ANIMATION_COUNT + 1;
constexpr uint8_t NO_ACTIVE_SCENE = SCENE_COUNT;
const int8_t pixelShifts[SHIFT_COUNT][2] = {
    {0, 0}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}
};

struct Snowflake {
    int16_t x;
    int16_t y;
    uint8_t speed;
    uint8_t tick;
    bool large;
};

Snowflake snowflakes[SNOWFLAKE_COUNT];
uint8_t decodedFrame[SPACE_ANIMATION_FRAME_BYTES];
uint8_t previousFrame[SPACE_ANIMATION_FRAME_BYTES];
uint8_t activeScene = NO_ACTIVE_SCENE;
uint32_t lastFrameMs = 0;
uint32_t transitionStartedMs = 0;
bool displaySleeping = false;
bool transitionActive = false;

void resetSnowflake(Snowflake &flake, bool aboveScreen = false) {
    flake.x = random(0, SCREEN_WIDTH);
    flake.y = aboveScreen ? random(-12, 0) : random(0, SCREEN_HEIGHT);
    flake.speed = random(1, 4);
    flake.tick = 0;
    flake.large = random(0, 4) == 0;
}

void drawSnowfall(uint32_t t, int8_t offsetX, int8_t offsetY) {
    const uint8_t snowPhase = (t / 8000) % 3;
    const uint8_t visibleCount = snowPhase == 0 ? SNOWFLAKE_COUNT : snowPhase == 1 ? 22 : 18;
    const float windWave = sinf(t * 0.00055f);

    for (uint8_t i = 0; i < visibleCount; ++i) {
        Snowflake &flake = snowflakes[i];
        if (++flake.tick >= flake.speed) {
            ++flake.y;
            flake.tick = 0;
            if (i % 3 == 0 || flake.large) {
                if (windWave > 0.55f) ++flake.x;
                if (windWave < -0.55f) --flake.x;
            }
            if (flake.speed == 1 && flake.y < SCREEN_HEIGHT - 2) {
                display.drawPixel(flake.x + offsetX, flake.y - 1 + offsetY, SSD1306_WHITE);
            }
        }

        if (flake.x < 0) {
            flake.x = SCREEN_WIDTH - 1;
        } else if (flake.x >= SCREEN_WIDTH) {
            flake.x = 0;
        }

        if (flake.y >= SCREEN_HEIGHT) {
            resetSnowflake(flake, true);
        }

        display.drawPixel(flake.x + offsetX, flake.y + offsetY, SSD1306_WHITE);
        if (flake.large) {
            display.drawPixel(flake.x - 1 + offsetX, flake.y + offsetY, SSD1306_WHITE);
            display.drawPixel(flake.x + 1 + offsetX, flake.y + offsetY, SSD1306_WHITE);
            display.drawPixel(flake.x + offsetX, flake.y - 1 + offsetY, SSD1306_WHITE);
            display.drawPixel(flake.x + offsetX, flake.y + 1 + offsetY, SSD1306_WHITE);
            if ((t / 140 + i) % 4 == 0) {
                display.drawPixel(flake.x - 1 + offsetX, flake.y - 1 + offsetY, SSD1306_WHITE);
                display.drawPixel(flake.x + 1 + offsetX, flake.y + 1 + offsetY, SSD1306_WHITE);
            }
        }
    }
}

void drawTwinkles(uint32_t t, int8_t offsetX, int8_t offsetY) {
    static constexpr int8_t stars[][2] = {
        {7, 8}, {119, 7}, {9, 48}, {117, 37}, {66, 5}, {55, 19}
    };

    for (uint8_t i = 0; i < sizeof(stars) / sizeof(stars[0]); ++i) {
        const uint8_t phase = ((t / 90) + i * 7) % 24;
        const int8_t x = stars[i][0] + offsetX;
        const int8_t y = stars[i][1] + offsetY;
        if (phase < 3) {
            display.drawPixel(x, y, SSD1306_WHITE);
            display.drawPixel(x - 1, y, SSD1306_WHITE);
            display.drawPixel(x + 1, y, SSD1306_WHITE);
            display.drawPixel(x, y - 1, SSD1306_WHITE);
            display.drawPixel(x, y + 1, SSD1306_WHITE);
        } else if (phase < 6) {
            display.drawPixel(x, y, SSD1306_WHITE);
        }
    }
}

void drawShootingStar(uint32_t t, int8_t offsetX, int8_t offsetY) {
    const uint32_t phase = t % 22000;
    if (phase < 900) {
        const int16_t x = SCREEN_WIDTH - phase / 22 + offsetX;
        const int16_t y = 4 + phase / 55 + offsetY;
        display.drawLine(x, y, x + 7, y - 2, SSD1306_WHITE);
        display.drawPixel(x + 9, y - 3, SSD1306_WHITE);
        display.drawPixel(x + 12, y - 4, SSD1306_WHITE);
    }
}

bool readBase64Value(uint8_t character, uint8_t &value) {
    if (character >= 'A' && character <= 'Z') {
        value = character - 'A';
        return true;
    }
    if (character >= 'a' && character <= 'z') {
        value = character - 'a' + 26;
        return true;
    }
    if (character >= '0' && character <= '9') {
        value = character - '0' + 52;
        return true;
    }
    if (character == '+') {
        value = 62;
        return true;
    }
    if (character == '/') {
        value = 63;
        return true;
    }
    if (character == '=') {
        value = 0;
        return true;
    }
    return false;
}

bool decodeAnimationFrame(uint8_t scene, uint16_t frame) {
    const char *encodedFrame = spaceAnimationFrames[scene][frame];
    uint16_t outputIndex = 0;

    for (uint16_t inputIndex = 0; inputIndex < SPACE_ANIMATION_BASE64_LENGTH; inputIndex += 4) {
        uint8_t values[4];
        for (uint8_t i = 0; i < 4; ++i) {
            const uint8_t character = pgm_read_byte(encodedFrame + inputIndex + i);
            if (!readBase64Value(character, values[i])) {
                return false;
            }
        }

        const uint32_t chunk =
            (static_cast<uint32_t>(values[0]) << 18) |
            (static_cast<uint32_t>(values[1]) << 12) |
            (static_cast<uint32_t>(values[2]) << 6) |
            values[3];

        if (outputIndex < SPACE_ANIMATION_FRAME_BYTES) {
            decodedFrame[outputIndex++] = chunk >> 16;
        }
        if (outputIndex < SPACE_ANIMATION_FRAME_BYTES) {
            decodedFrame[outputIndex++] = chunk >> 8;
        }
        if (outputIndex < SPACE_ANIMATION_FRAME_BYTES) {
            decodedFrame[outputIndex++] = chunk;
        }
    }

    return outputIndex == SPACE_ANIMATION_FRAME_BYTES;
}

void applyRadialTransition(uint16_t progress) {
    uint8_t *currentFrame = display.getBuffer();
    const int32_t radius = (94L * progress) / 1000;
    const int32_t radiusSquared = radius * radius;

    for (int16_t y = 0; y < SCREEN_HEIGHT; ++y) {
        for (int16_t x = 0; x < SCREEN_WIDTH; ++x) {
            const int32_t dx = x - SCREEN_WIDTH / 2;
            const int32_t dy = y - SCREEN_HEIGHT / 2;
            const int32_t distanceSquared = dx * dx + 4 * dy * dy;
            const int32_t dither = ((x * 5 + y * 3) & 3) * 45;
            if (distanceSquared > radiusSquared + dither) {
                const uint16_t index = (y / 8) * SCREEN_WIDTH + x;
                const uint8_t mask = 1U << (y & 7);
                currentFrame[index] = (currentFrame[index] & ~mask) |
                                      (previousFrame[index] & mask);
            }
        }
    }
}

void setup() {
    Serial.begin(115200);
    Wire.begin(SDA_PIN, SCL_PIN);
    Wire.setClock(400000);

    if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDR)) {
        Serial.println("SSD1306 allocation failed");
        while (true) {
            delay(1000);
        }
    }

    display.setRotation(0);
    display.ssd1306_command(0x81);
    display.ssd1306_command(0x60);

    randomSeed(esp_random());
    for (uint8_t i = 0; i < SNOWFLAKE_COUNT; ++i) {
        resetSnowflake(snowflakes[i]);
    }
}

void loop() {
    const uint32_t now = millis();
    const uint32_t restPhase = now % REST_INTERVAL_MS;
    const bool shouldSleep = restPhase >= REST_INTERVAL_MS - REST_DURATION_MS;

    if (shouldSleep) {
        if (!displaySleeping) {
            display.ssd1306_command(0xAE);
            displaySleeping = true;
        }
        return;
    }

    if (displaySleeping) {
        display.ssd1306_command(0xAF);
        displaySleeping = false;
        lastFrameMs = 0;
    }

    if (now - lastFrameMs < 75) {
        return;
    }
    lastFrameMs = now;

    const uint8_t scene = (now / SCENE_DURATION_MS) % SCENE_COUNT;
    if (scene != activeScene) {
        if (activeScene != NO_ACTIVE_SCENE) {
            memcpy(previousFrame, display.getBuffer(), sizeof(previousFrame));
            transitionStartedMs = now;
            transitionActive = true;
        }
        activeScene = scene;
    }

    const uint32_t sceneElapsed = now % SCENE_DURATION_MS;
    const uint8_t shiftIndex = (now / SHIFT_INTERVAL_MS) % SHIFT_COUNT;
    const int8_t offsetX = pixelShifts[shiftIndex][0];
    const int8_t offsetY = pixelShifts[shiftIndex][1];
    display.clearDisplay();
    if (scene == 0) {
        display.drawBitmap(offsetX, offsetY, winterFrame,
                           SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
        drawTwinkles(now, offsetX, offsetY);
        drawShootingStar(now, offsetX, offsetY);
        drawSnowfall(now, offsetX, offsetY);
    } else {
        const uint8_t animation = scene - 1;
        const uint16_t frame =
            (sceneElapsed * SPACE_ANIMATION_FRAME_COUNT) / SCENE_DURATION_MS;
        if (!decodeAnimationFrame(animation, frame)) {
            Serial.println("Invalid OLED animation frame data");
            return;
        }
        display.drawBitmap(offsetX, offsetY, decodedFrame,
                           SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
    }

    if (transitionActive) {
        const uint32_t transitionElapsed = now - transitionStartedMs;
        if (transitionElapsed < TRANSITION_DURATION_MS) {
            const uint16_t progress = (transitionElapsed * 1000UL) / TRANSITION_DURATION_MS;
            applyRadialTransition(progress);
        } else {
            transitionActive = false;
        }
    }

    display.display();
}
