#ifndef PID_H
#define PID_H

#include <Arduino.h>

class PIDController {
  private:
    float _integral;
    float _prevError;
    int _pinA, _pinB; // Піни драйвера (A і B)
    int _lastPWM;
    
    // Коефіцієнти
    float _Kp;
    float _Ki;
    float _Kd;

    // Мін. ШІМ, щоб підтримувати рух (Кінетичне тертя)
    int _minPWM; 
    // ШІМ для стартового ривка (Тертя спокою)
    int _kickPWM;
    // Макс. ШІМ
    int _maxPWM;

  public:
    PIDController(int pinA, int pinB) {
      _pinA = pinA; _pinB = pinB;
      _integral = 0; _prevError = 0; _lastPWM = 0;
      
      // Дефолтні налаштування
      _Kp = 2.0; _Ki = 0.5; _Kd = 0.0;
      _minPWM = 45;  // Тепер тут має бути значення, при якому колесо просто НЕ зупиняється (менше ніж раніше)
      _kickPWM = 150; // А тут потужність, щоб гарантовано зірвати його з місця
      _maxPWM = 255;
    }

    void begin() { pinMode(_pinA, OUTPUT); pinMode(_pinB, OUTPUT); stop(); }

    void setTunings(float Kp, float Ki, float Kd) {
       _Kp = Kp; _Ki = Ki; _Kd = Kd;
    }

    // Головна математика (ЗНАКОВА!)
    void compute(float target, float current) {
      // 1. Якщо ціль 0 - просто гальмуємо і скидаємо PID
      if (target == 0) {
        stop();
        return;
      }

      // 2. Помилка (зі знаком!)
      float error = target - current;
      
      // 3. P-term
      float P = _Kp * error;

      // 4. I-term (із захистом від насичення)
      _integral += error;
      float I_limit = 1000.0; 
      if (_Ki > 0) I_limit = _maxPWM / _Ki; 
      _integral = constrain(_integral, -I_limit, I_limit);
      
      float I = _Ki * _integral;

      // 5. D-term
      float D = _Kd * (error - _prevError);
      _prevError = error;

      // 6. Вихід (це "бажана швидкість" від ПІД)
      float output = P + I + D;
      
      // --- СТРУКТУРНЕ ВИПРАВЛЕННЯ: Stiction Boost (Кікстартер) ---
      // Визначаємо, який базовий ШІМ нам потрібен зараз
      int currentBasePWM = _minPWM;
      
      // Якщо колесо стоїть (або ледь-ледь рухається), даємо стартовий імпульс
      if (abs(current) < 0.5) {
          currentBasePWM = _kickPWM;
      }

      // Завжди даємо моторам мінімальний поштовх в сторону ЦІЛІ
      if (target > 0) {
          output += currentBasePWM;
      } else if (target < 0) {
          output -= currentBasePWM;
      }
      
      // 7. Перетворення у ШІМ та ЖОРСТКИЙ ЗАХИСТ НАПРЯМКУ
      int pwm = 0;
      int dir = 0; 

      if (target > 0) {
          // Якщо мета їхати вперед, але ПІД хоче назад (output < 0) -> просто глушимо мотор
          if (output < 0) output = 0; 
          pwm = (int)output;
          dir = 1;
      } 
      else if (target < 0) {
          // Якщо мета їхати назад, але ПІД хоче вперед (output > 0) -> просто глушимо мотор
          if (output > 0) output = 0; 
          pwm = (int)(-output);
          dir = -1;
      }

      // Обрізаємо ШІМ до меж
      pwm = constrain(pwm, 0, _maxPWM);
      _lastPWM = (dir * pwm); // Зберігаємо зі знаком для логів

      // 8. Керування драйвером
      driveHardware(pwm, dir);
    }

    void driveHardware(int pwm, int dir) {
      if (dir == 1) { // Вперед
        analogWrite(_pinA, pwm); 
        analogWrite(_pinB, 0);
      } else if (dir == -1) { // Назад
        analogWrite(_pinA, 0); 
        analogWrite(_pinB, pwm);
      } else { // Стоп
        stop();
      }
    }

    void stop() {
      analogWrite(_pinA, 0); analogWrite(_pinB, 0);
      _integral = 0; _prevError = 0; _lastPWM = 0;
    }
    
    int getLastPWM() { return _lastPWM; }
    float getI(){ return _Ki; }
    float getP(){ return _Kp; }
    float getD(){ return _Kd; }
    
    void setMinPWM(int minPWM) { 
        _minPWM = constrain(minPWM, 0, 255); 
    }
    int getMinPWM() { return _minPWM; }

    // --- НОВІ МЕТОДИ ДЛЯ КІКСТАРТЕРУ ---
    void setKickPWM(int kickPWM) {
        _kickPWM = constrain(kickPWM, 0, 255);
    }
    int getKickPWM() { return _kickPWM; }
};

#endif