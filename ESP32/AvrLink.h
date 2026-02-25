#ifndef AVR_LINK_H
#define AVR_LINK_H

#include <Arduino.h>
#include "Chassis.h"

class AvrLink {
  private:
    HardwareSerial* _uart;
    Chassis* _chassis; // Посилання на шасі для передачі даних
    
    String inputBuffer = "";
    unsigned long lastSensorTime = 0;
    const int SAFETY_TIMEOUT = 500; // мс
    bool isConnected = false;

  public:
    String lastRawPacket = ""; // Зберігаємо для логів, якщо треба
    bool hasNewData = false;
    // Конструктор
    AvrLink(HardwareSerial& uart, Chassis& chassis) {
        _uart = &uart;
        _chassis = &chassis;
    }

    // Метод, який має крутитися в loop()
    void handle() {
        // 1. Читаємо UART
        while (_uart->available()) {
            char inChar = (char)_uart->read();

            if (inChar == '$') {
                inputBuffer = "$";
            } 
            else if (inChar == ';') {
                lastRawPacket = inputBuffer + ";";
                inputBuffer.remove(0, 1); // Видаляємо '$'

                // --- ПАРСИНГ ---
                int idx = inputBuffer.indexOf(',');
                inputBuffer = inputBuffer.substring(idx + 1); // Пропускаємо DT

                idx = inputBuffer.indexOf(','); int rawFL = inputBuffer.substring(0, idx).toInt(); inputBuffer = inputBuffer.substring(idx + 1);
                idx = inputBuffer.indexOf(','); int rawFR = inputBuffer.substring(0, idx).toInt(); inputBuffer = inputBuffer.substring(idx + 1);
                idx = inputBuffer.indexOf(','); int rawRL = inputBuffer.substring(0, idx).toInt(); inputBuffer = inputBuffer.substring(idx + 1);
                idx = inputBuffer.indexOf(','); int rawRR = inputBuffer.substring(0, idx).toInt(); inputBuffer = inputBuffer.substring(idx + 1);

                // Відправляємо чисті дані в Шасі
                _chassis->updateSensors(rawFL, rawFR, rawRL, rawRR);
                
                lastSensorTime = millis();
                isConnected = true;
                hasNewData = true;
                inputBuffer = "";
            } 
            else {
                if (inChar != '\r' && inChar != '\n') {
                    inputBuffer += inChar;
                }
            }
        }

        // 2. БЕЗПЕКА (Watchdog зв'язку з AVR)
        if (isConnected && (millis() - lastSensorTime > SAFETY_TIMEOUT)) {
            // Зупиняємо тільки якщо ми намагалися кудись їхати
            if (_chassis->targetFL != 0 || _chassis->targetFR != 0) {
                Serial.println("ERR: Sensor Timeout! Emergency Stop.");
                _chassis->stop();
            }
            isConnected = false; // Знімаємо прапорець, щоб не спамити зупинкою
        }
    }
};

#endif