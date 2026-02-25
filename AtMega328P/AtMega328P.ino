/*
 * SLAVE FIRMWARE (ATmega328P) - ASYNC SONAR & ENCODERS
 * Protocol: UART @ 115200 baud
 * Hardware:
 * - Encoders: A0, A1, A2, A3
 * - Sonar L:  D2 (Echo), D12 (Trig shared)
 * - Sonar C:  D3 (Echo), D12 (Trig shared)
 * - Sonar R:  A4 (Echo), D12 (Trig shared) <--- NEW PIN!
 */

// --- ПІНИ ---
// Port C (Analog pins used as Digital)
#define ENC_FL A0 
#define ENC_FR A1 
#define ENC_RL A2 
#define ENC_RR A3 
#define ECHO_R A4 // PCINT12

// External Interrupts
#define ECHO_L 2  // INT0
#define ECHO_C 3  // INT1

#define SONAR_TRIG 12

// --- ГЛОБАЛЬНІ ЗМІННІ (Результати) ---
// Енкодери
volatile unsigned int encoderTicks[4] = {0};
unsigned int lastEncoderTicks[4] = {0};

// Сонари (останні виміряні значення в мкс)
// Volatile, бо пишуться в перериваннях, а читаються в loop
volatile unsigned long resultL = 0;
volatile unsigned long resultC = 0;
volatile unsigned long resultR = 0;

// Тимчасові змінні для розрахунку тривалості
volatile unsigned long startL=0, startC=0, startR=0;

// Змінна для відстеження змін на Port C
volatile byte lastPortC = 0;

// --- ТАЙМІНГИ ---
unsigned long lastSendTime = 0;
const int SEND_INTERVAL = 50;  // Часто (20 Гц) для плавності PID

unsigned long lastSonarTime = 0;
const int SONAR_INTERVAL = 150; // Рідше (6-7 Гц) для стабільності звуку

void setup() {
  Serial.begin(115200);

  // 1. Налаштування PORT C (A0-A4)
  DDRC &= ~B00111111; // Входи
  PORTC |= B00011111; // Підтяжка тільки для енкодерів (A0-A3)

  PCICR |= (1 << PCIE1); // Вмикаємо переривання Port C
  // Маска: A0, A1, A2, A3, A4
  PCMSK1 |= (1 << PCINT8) | (1 << PCINT9) | (1 << PCINT10) | (1 << PCINT11) | (1 << PCINT12);
  lastPortC = PINC;

  // 2. Сонари
  pinMode(SONAR_TRIG, OUTPUT);
  digitalWrite(SONAR_TRIG, LOW);
  pinMode(ECHO_L, INPUT);
  pinMode(ECHO_C, INPUT);
  attachInterrupt(digitalPinToInterrupt(ECHO_L), isrL, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ECHO_C), isrC, CHANGE);
}

void loop() {
  unsigned long currentTime = millis();

  // --- ЗАДАЧА 1: ПІНГ СОНАРІВ (Рідко) ---
  if (currentTime - lastSonarTime >= SONAR_INTERVAL) {
    lastSonarTime = currentTime;
    
    // Просто посилаємо імпульс.
    // Обробка ехо відбудеться автоматично в перериваннях, 
    // і оновляться змінні resultL, resultC, resultR.
    digitalWrite(SONAR_TRIG, HIGH);
    delayMicroseconds(10);
    digitalWrite(SONAR_TRIG, LOW);
  }

  // --- ЗАДАЧА 2: ВІДПРАВКА ДАНИХ (Часто) ---
  if (currentTime - lastSendTime >= SEND_INTERVAL) {
    unsigned int dt = currentTime - lastSendTime;
    lastSendTime = currentTime;

    // Атомарне копіювання всіх даних
    // Ми "заморожуємо" переривання на мить, щоб забрати цілісні дані
    unsigned long rL, rC, rR;
    unsigned int curTicks[4];

    noInterrupts(); 
    rL = resultL; rC = resultC; rR = resultR;
    for(int i=0; i<4; i++) curTicks[i] = encoderTicks[i];
    interrupts(); 

    // Розрахунок Delta для енкодерів
    int dTicks[4];
    for(int i=0; i<4; i++) {
        dTicks[i] = curTicks[i] - lastEncoderTicks[i];
        lastEncoderTicks[i] = curTicks[i];
    }

    // Відправка пакету
    // Формат: $dt,dFL,dFR,dRL,dRR,L_us,C_us,R_us;
    Serial.print('$'); 
    Serial.print(dt); Serial.print(',');
    
    Serial.print(dTicks[0]); Serial.print(',');
    Serial.print(dTicks[1]); Serial.print(',');
    Serial.print(dTicks[2]); Serial.print(',');
    Serial.print(dTicks[3]); Serial.print(',');
    
    Serial.print(rL); Serial.print(',');
    Serial.print(rC); Serial.print(',');
    Serial.print(rR); 
    Serial.print(';'); Serial.println();
  }
}

// --- ПЕРЕРИВАННЯ ---

// Лівий (D2)
void isrL() {
  if (PIND & (1 << 2)) startL = micros();
  else resultL = micros() - startL;
}

// Центральний (D3)
void isrC() {
  if (PIND & (1 << 3)) startC = micros();
  else resultC = micros() - startC;
}

// Гібридний для A0-A4
ISR(PCINT1_vect) {
  byte curr = PINC;            
  byte change = curr ^ lastPortC; 

  // Енкодери (A0-A3)
  if (change & 1) encoderTicks[0]++; 
  if (change & 2) encoderTicks[1]++; 
  if (change & 4) encoderTicks[2]++; 
  if (change & 8) encoderTicks[3]++; 

  // Правий Сонар (A4 -> біт 4 -> вага 16)
  if (change & 16) { 
      if (curr & 16) startR = micros();
      else resultR = micros() - startR;
  }

  lastPortC = curr; 
}