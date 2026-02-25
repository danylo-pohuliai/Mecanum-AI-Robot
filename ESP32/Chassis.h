#ifndef CHASSIS_H
#define CHASSIS_H

#include <Arduino.h>
#include "PID.h"

class Chassis {
  private:
    unsigned long lastPidTime = 0;
    const int PID_INTERVAL = 20; // 50 Гц для стабільності
    const float K_FILTER = 0.6;  // Коефіцієнт фільтра

  public:
    // Об'єкти ПІД-регуляторів
    PIDController pidFL;
    PIDController pidFR;
    PIDController pidRL;
    PIDController pidRR;

    // Змінні швидкостей
    float targetFL = 0, targetFR = 0, targetRL = 0, targetRR = 0;
    float actualFL = 0, actualFR = 0, actualRL = 0, actualRR = 0;

    // Конструктор ініціалізує піни драйверів
    Chassis(int flA, int flB, int frA, int frB, int rlA, int rlB, int rrA, int rrB) 
      : pidFL(flA, flB), pidFR(frA, frB), pidRL(rlA, rlB), pidRR(rrA, rrB) {}

    // Викликається один раз у setup()
    void begin() {
        pidFL.begin(); 
        pidFR.begin(); 
        pidRL.begin(); 
        pidRR.begin();
        setAllTunings(2.0, 0.5, 0.0); // Дефолтні налаштування
    }

    // Встановлення цільових швидкостей
    void setTargets(float fl, float fr, float rl, float rr) {
        targetFL = fl; 
        targetFR = fr; 
        targetRL = rl; 
        targetRR = rr;
    }

    // Встановлення однакових коефіцієнтів для всіх коліс
    void setAllTunings(float p, float i, float d) {
        pidFL.setTunings(p, i, d);
        pidFR.setTunings(p, i, d);
        pidRL.setTunings(p, i, d);
        pidRR.setTunings(p, i, d);
    }

    // Екстрена та звичайна зупинка
    void stop() {
        setTargets(0, 0, 0, 0);
        pidFL.stop(); 
        pidFR.stop(); 
        pidRL.stop(); 
        pidRR.stop();
    }

    // Оновлення сенсорів (викликається з AvrLink)
    void updateSensors(int rawFL, int rawFR, int rawRL, int rawRR) {
        // 1. Відновлення знаків (реверс енкодерів)
        float signFL = (targetFL < 0) ? -1.0 : 1.0;
        float signFR = (targetFR < 0) ? -1.0 : 1.0;
        float signRL = (targetRL < 0) ? -1.0 : 1.0;
        float signRR = (targetRR < 0) ? -1.0 : 1.0;

        float signedRawFL = abs(rawFL) * signFL;
        float signedRawFR = abs(rawFR) * signFR;
        float signedRawRL = abs(rawRL) * signRL;
        float signedRawRR = abs(rawRR) * signRR;

        // 2. Фільтрація шумів
        actualFL = (actualFL * (1.0 - K_FILTER)) + (signedRawFL * K_FILTER);
        actualFR = (actualFR * (1.0 - K_FILTER)) + (signedRawFR * K_FILTER);
        actualRL = (actualRL * (1.0 - K_FILTER)) + (signedRawRL * K_FILTER);
        actualRR = (actualRR * (1.0 - K_FILTER)) + (signedRawRR * K_FILTER);
    }

    // Головний цикл розрахунку (викликається постійно в loop)
    void runPID() {
        if (millis() - lastPidTime >= PID_INTERVAL) {
            lastPidTime = millis();
            pidFL.compute(targetFL, actualFL);
            pidFR.compute(targetFR, actualFR);
            pidRL.compute(targetRL, actualRL);
            pidRR.compute(targetRR, actualRR);
        }
    }

    void setAllMinPWM(int m) {
        pidFL.setMinPWM(m);
        pidFR.setMinPWM(m);
        pidRL.setMinPWM(m);
        pidRR.setMinPWM(m);
    }
    
    void setAllKickPWM(int k) {
        pidFL.setKickPWM(k);
        pidFR.setKickPWM(k);
        pidRL.setKickPWM(k);
        pidRR.setKickPWM(k);
    }
};

#endif