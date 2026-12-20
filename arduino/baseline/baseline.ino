/* Baseline: Arduino + Serial only, NO cipher. Used to measure the cipher's own size by subtraction. */
#include <Arduino.h>
static uint8_t data[8] = {0x01,0x23,0x45,0x67,0x89,0xab,0xcd,0xef};
void setup()
{
    Serial.begin(115200);
    for (int i = 0; i < 8; i++) Serial.print(data[i], HEX);
    Serial.println();
}
void loop() {}
