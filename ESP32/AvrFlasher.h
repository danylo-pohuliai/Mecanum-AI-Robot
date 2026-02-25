#ifndef AVR_FLASHER_H
#define AVR_FLASHER_H

#include <Arduino.h>
#include <FS.h>
#include <LittleFS.h>

// --- КОНСТАНТИ ПРОТОКОЛУ (STK500v1) ---
#define STK_OK              0x10
#define STK_INSYNC          0x14
#define STK_GET_SYNC        0x30
#define STK_ENTER_PROG      0x50
#define STK_LEAVE_PROG      0x51
#define STK_LOAD_ADDRESS    0x55
#define STK_PROG_PAGE       0x64
#define STK_CRC_EOP         0x20

class AvrFlasher {
  private:
    int _resetPin;
    HardwareSerial* _uart;
    int _rxPin, _txPin;
    const int PAGE_SIZE = 128; // Розмір сторінки для ATmega328P

    void flushRx() {
      while (_uart->available()) _uart->read();
    }

    void sendByte(uint8_t b) {
      _uart->write(b);
    }

    int getByte(int timeout = 1000) {
      unsigned long start = millis();
      while (millis() - start < timeout) {
        if (_uart->available()) return _uart->read();
      }
      return -1;
    }

    bool getSync(Stream& log) {
      sendByte(STK_GET_SYNC);
      sendByte(STK_CRC_EOP);
      if (getByte() != STK_INSYNC) { flushRx(); return false; }
      if (getByte() != STK_OK) { flushRx(); return false; }
      return true;
    }

    // --- ДОПОМІЖНІ ФУНКЦІЇ (HEX PARSER) ---

    byte hexCharToByte(char c) {
      if (c >= '0' && c <= '9') return c - '0';
      if (c >= 'A' && c <= 'F') return 10 + c - 'A';
      if (c >= 'a' && c <= 'f') return 10 + c - 'a';
      return 0;
    }

    byte parseByte(String& line, int idx) {
      return (hexCharToByte(line[idx]) << 4) | hexCharToByte(line[idx + 1]);
    }

    bool writePageToAVR(uint16_t wordAddress, byte* data, int len, Stream& log) {
        sendByte(STK_LOAD_ADDRESS);
        sendByte(wordAddress & 0xFF);
        sendByte((wordAddress >> 8) & 0xFF);
        sendByte(STK_CRC_EOP);
        
        if (getByte() != STK_INSYNC || getByte() != STK_OK) {
            log.printf("ERR: Set Addr 0x%04X\n", wordAddress);
            return false;
        }

        sendByte(STK_PROG_PAGE);
        sendByte((len >> 8) & 0xFF);
        sendByte(len & 0xFF);
        sendByte('F'); 
        for (int i = 0; i < len; i++) sendByte(data[i]);
        sendByte(STK_CRC_EOP);
        
        if (getByte() != STK_INSYNC || getByte() != STK_OK) {
            log.printf("ERR: Write Page 0x%04X\n", wordAddress);
            return false;
        }
        return true;
    }

  public:
    AvrFlasher(int resetPin, HardwareSerial& serial, int rxPin, int txPin) {
      _resetPin = resetPin;
      _uart = &serial;
      _rxPin = rxPin;
      _txPin = txPin;
    }

    bool flash(String filename, Stream& log) {
      File f = LittleFS.open(filename, "r");
      if (!f) {
        log.println("ERR: File not found");
        return false;
      }

      bool isHex = filename.endsWith(".hex") || filename.endsWith(".HEX");
      log.printf(">>> START FLASH (%s) <<<\n", isHex ? "HEX Mode" : "BIN Mode");

      _uart->end(); delay(100);
      _uart->begin(57600, SERIAL_8N1, _rxPin, _txPin);
      
      log.print("Syncing...");
      pinMode(_resetPin, OUTPUT);
      digitalWrite(_resetPin, LOW); delay(100);
      pinMode(_resetPin, INPUT); delay(200);

      bool synced = false;
      unsigned long startSync = millis();
      while (millis() - startSync < 3000) { 
          if (getSync(log)) { synced = true; break; }
          delay(10); 
      }

      if (!synced) {
          log.println(" FAIL: No Sync.");
          f.close(); return false;
      }
      log.println(" OK!");

      sendByte(STK_ENTER_PROG); sendByte(STK_CRC_EOP);
      getByte(); getByte(); 

      log.println("Flashing...");
      bool success = true;

      if (!isHex) {
          // --- BIN MODE ---
          byte buff[PAGE_SIZE];
          uint16_t address = 0; 
          while (f.available()) {
            int bytesRead = f.read(buff, PAGE_SIZE);
            if (bytesRead == 0) break;
            if (!writePageToAVR(address, buff, bytesRead, log)) { success = false; break; }
            address += (bytesRead / 2);
          }
      } 
      else {
          // --- HEX MODE (ВИПРАВЛЕНО) ---
          byte pageBuff[PAGE_SIZE];
          memset(pageBuff, 0xFF, PAGE_SIZE);
          
          uint16_t currentBaseAddr = 0xFFFF; 
          
          while (f.available()) {
            String line = f.readStringUntil('\n');
            line.trim();
            if (line.length() == 0 || line[0] != ':') continue;

            int len = parseByte(line, 1);
            int addrHigh = parseByte(line, 3);
            int addrLow = parseByte(line, 5);
            int type = parseByte(line, 7);
            
            uint16_t lineAddr = (addrHigh << 8) | addrLow;

            if (type == 1) break; // EOF
            
            // Якщо є Extended Address (тип 04) - ігноруємо, 
            // бо для 328P він завжди 0 і нам вистачає 16-бітних адрес.
            
            if (type == 0) {
                // Перевіряємо КОЖЕН БАЙТ, щоб безпечно переходити між сторінками
                for (int i = 0; i < len; i++) {
                    uint16_t byteAddr = lineAddr + i;
                    uint16_t pageAddr = byteAddr & ~(PAGE_SIZE - 1);

                    // Якщо адреса перескочила на нову сторінку
                    if (pageAddr != currentBaseAddr) {
                        // Якщо буфер не порожній - записуємо стару сторінку
                        if (currentBaseAddr != 0xFFFF) {
                            if (!writePageToAVR(currentBaseAddr / 2, pageBuff, PAGE_SIZE, log)) {
                                success = false; break;
                            }
                        }
                        // Готуємо нову сторінку
                        currentBaseAddr = pageAddr;
                        memset(pageBuff, 0xFF, PAGE_SIZE);
                    }

                    // Читаємо байт з рядка і записуємо в буфер сторінки
                    byte val = parseByte(line, 9 + (i * 2));
                    pageBuff[byteAddr - currentBaseAddr] = val;
                }
                if (!success) break;
            }
          }
          
          // Записуємо залишки (останню сторінку)
          if (success && currentBaseAddr != 0xFFFF) {
              if (!writePageToAVR(currentBaseAddr / 2, pageBuff, PAGE_SIZE, log)) success = false;
          }
      }
      
      sendByte(STK_LEAVE_PROG); sendByte(STK_CRC_EOP);
      f.close();
      
      if (success) {
          log.println(">>> SUCCESS! <<<");
          pinMode(_resetPin, OUTPUT); digitalWrite(_resetPin, LOW);
          delay(50); pinMode(_resetPin, INPUT);
      } else {
          log.println(">>> FAILED <<<");
      }
      
      _uart->end();
      _uart->begin(115200, SERIAL_8N1, _rxPin, _txPin);
      
      return success;
    }
};

#endif