#include "BluetoothSerial.h"
#include <LittleFS.h> 
#include "AvrFlasher.h"
#include "WebInterface.h"
#include "Chassis.h"
#include "AvrLink.h"
#include "CommandParser.h"

BluetoothSerial SerialBT;
HardwareSerial SensorSerial(2); 

// 1. Інструменти
AvrFlasher flasher(27, SensorSerial, 4, 5);
WebInterface webUpdater(flasher, SerialBT);

// 2. Модулі робота
Chassis robot(19, 18, 17, 16, 26, 25, 33, 32);
AvrLink avr(SensorSerial, robot); 
CommandParser parser(SerialBT, robot, webUpdater, avr);

void setup() {
  Serial.begin(115200);
  LittleFS.begin(true);

  SerialBT.begin("MecanumMaster"); 
  SerialBT.println("System Ready.");

  SensorSerial.begin(115200, SERIAL_8N1, 4, 5); 

  robot.begin(); 
}

void loop() {
  // 1. Слухаємо команди (Bluetooth та Логування)
  parser.handle();

  // 2. Режим обслуговування (Wi-Fi та Прошивка)
  if (webUpdater.isActive()) {
    webUpdater.handle();
    
    if (webUpdater.shouldFlashAvr) {
      webUpdater.shouldFlashAvr = false;
      SerialBT.println(">>> STARTING AVR FLASH <<<");
      
      robot.stop();
      while(SensorSerial.available()) SensorSerial.read();

      String targetFile = "";
      if (LittleFS.exists("/slave.bin")) targetFile = "/slave.bin";
      else if (LittleFS.exists("/slave.hex")) targetFile = "/slave.hex";

      if (targetFile == "") {
          SerialBT.println(">>> FLASH FAILED: No firmware file found <<<");
      } else {
          if (flasher.flash(targetFile, SerialBT)) SerialBT.println(">>> FLASH SUCCESS! <<<");
          else SerialBT.println(">>> FLASH FAILED! Check logs. <<<");
      }
    }
    return; // У режимі Wi-Fi мотори не крутяться
  }

  // 3. Нормальна робота (Читання сенсорів та ПІД)
  avr.handle();
  robot.runPID();
}