#ifndef WEB_INTERFACE_H
#define WEB_INTERFACE_H

#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <LittleFS.h>
#include "BluetoothSerial.h"
#include "AvrFlasher.h"

class WebInterface {
  private:
    WebServer server;
    AvrFlasher* _flasher;
    BluetoothSerial* _bt;
    bool _isActive;
    File _fsUploadFile; // Змінна для утримання файлу під час завантаження

  public:
    WebInterface(AvrFlasher& flasher, BluetoothSerial& bt) : server(80) {
      _flasher = &flasher;
      _bt = &bt;
      _isActive = false;
    }

    bool isActive() { return _isActive; }
    
    // Прапорець для головного циклу
    bool shouldFlashAvr = false;
    String avrFirmwarePath = "/slave.bin";

    void start() {
      if (_isActive) return;
      
      _bt->println("Starting WiFi AP...");

      WiFi.softAP("MecanumRobot_Setup", "12345678"); 
      IPAddress IP = WiFi.softAPIP();
      WiFi.setSleep(false);
      _bt->print("AP Started. IP: "); 
      _bt->println(IP);

      setupRoutes();
      
      server.begin();
      _isActive = true;
    }

    void stop() {
      server.stop();
      WiFi.softAPdisconnect(true);
      _isActive = false;
      _bt->println("Web Interface Stopped.");
    }

    void handle() {
      if (_isActive) server.handleClient();
    }

  private:
    // Допоміжна функція для отримання списку файлів у JSON
    String getFileList() {
      String output = "[";
      File root = LittleFS.open("/");
      if (root && root.isDirectory()) {
          File file = root.openNextFile();
          while (file) {
              if (output != "[") output += ",";
              output += "{\"name\":\"";
              // Прибираємо слеш на початку для краси
              String fileName = String(file.name());
              if (fileName.startsWith("/")) fileName = fileName.substring(1);
              output += fileName;
              output += "\",\"size\":";
              output += String(file.size());
              output += "}";
              file = root.openNextFile();
          }
      }
      output += "]";
      return output;
    }

    void setupRoutes() {
      // --- API: СПИСОК ФАЙЛІВ ---
      server.on("/list", HTTP_GET, [this]() {
        server.send(200, "application/json", getFileList());
      });

      // --- API: ВИДАЛЕННЯ ФАЙЛІВ ---
      server.on("/delete", HTTP_DELETE, [this]() {
        if (!server.hasArg("path")) {
          server.send(500, "text/plain", "BAD ARGS");
          return;
        }
        String path = server.arg("path");
        if (!path.startsWith("/")) path = "/" + path; // LittleFS любить шляхи з /
        
        if (LittleFS.exists(path)) {
          LittleFS.remove(path);
          server.send(200, "text/plain", "Deleted");
          _bt->print("File deleted: "); _bt->println(path);
        } else {
          server.send(404, "text/plain", "File Not Found");
        }
      });

      // --- API: ЗАВАНТАЖЕННЯ БУДЬ-ЯКОГО ФАЙЛУ (File Manager) ---
      server.on("/upload", HTTP_POST, 
        [this]() { server.send(200, "text/plain", "OK"); }, // Відповідь після завершення
        [this]() { // Обробка потоку даних
          HTTPUpload& upload = server.upload();
          if (upload.status == UPLOAD_FILE_START) {
            String filename = upload.filename;
            if (!filename.startsWith("/")) filename = "/" + filename;
            _fsUploadFile = LittleFS.open(filename, "w");
          } else if (upload.status == UPLOAD_FILE_WRITE) {
            if (_fsUploadFile) _fsUploadFile.write(upload.buf, upload.currentSize);
          } else if (upload.status == UPLOAD_FILE_END) {
            if (_fsUploadFile) _fsUploadFile.close();
            _bt->print("File Uploaded: "); _bt->println(upload.filename);
          }
        }
      );

      // --- СПЕЦІАЛЬНИЙ UPLOAD ДЛЯ AVR (зберігає як slave.bin) ---
      // --- СПЕЦІАЛЬНИЙ UPLOAD ДЛЯ AVR ---
      server.on("/upload_avr", HTTP_POST, 
        [this]() { server.send(200, "text/plain", "AVR Uploaded"); },
        [this]() {
          HTTPUpload& upload = server.upload();
          if (upload.status == UPLOAD_FILE_START) {
            
            // Дивимося на розширення оригінального файлу
            if (upload.filename.endsWith(".hex") || upload.filename.endsWith(".HEX")) {
                avrFirmwarePath = "/slave.hex";
            } else {
                avrFirmwarePath = "/slave.bin";
            }

            // Зберігаємо з правильним розширенням
            _fsUploadFile = LittleFS.open(avrFirmwarePath, "w");
            _bt->printf("AVR Upload Start: %s\n", avrFirmwarePath.c_str());
            
          } else if (upload.status == UPLOAD_FILE_WRITE) {
            if (_fsUploadFile) _fsUploadFile.write(upload.buf, upload.currentSize);
          } else if (upload.status == UPLOAD_FILE_END) {
            if (_fsUploadFile) {
                _fsUploadFile.close();
                shouldFlashAvr = true; // Ставимо прапорець
                _bt->println("AVR Ready to Flash.");
            }
          }
        }
      );

      server.on("/update_esp", HTTP_POST, 
        [this]() {
          // Ця частина викликається, коли файл ПОВНІСТЮ завантажено (або сталася фатальна помилка)
          server.sendHeader("Connection", "close");
          
          if (Update.hasError()) {
            server.send(500, "text/plain", "Update Failed. Check Bluetooth logs.");
            _bt->println("\n[OTA] FINAL STATUS: FAILED");
          } else {
            server.send(200, "text/plain", "Update Success! Rebooting...");
            _bt->println("\n[OTA] FINAL STATUS: SUCCESS");
            _bt->println("[OTA] Rebooting ESP32 in 1 second...");
            delay(1000);
            ESP.restart();
          }
        },
        [this]() {
          // Ця частина викликається багаторазово під час передачі шматків файлу
          HTTPUpload& upload = server.upload();

          // 1. СТАРТ ЗАВАНТАЖЕННЯ
          if (upload.status == UPLOAD_FILE_START) {
            _bt->println("\n==================================");
            _bt->printf("[OTA] START: File '%s'\n", upload.filename.c_str());
            
            // Запускаємо оновлення. UPDATE_SIZE_UNKNOWN - це нормально
            if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
              _bt->print("[OTA] ERROR at START: ");
              Update.printError(*_bt);
            } else {
              _bt->println("[OTA] Flash memory initialized.");
            }
          } 
          
          // 2. ПРОЦЕС ЗАПИСУ (ШМАТКИ ДАНИХ)
          else if (upload.status == UPLOAD_FILE_WRITE) {
            if (!Update.hasError()) {
              if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
                _bt->print("\n[OTA] ERROR during WRITE: ");
                Update.printError(*_bt);
              } 
            }
          } 
          
          // 3. УСПІШНЕ ЗАВЕРШЕННЯ ПЕРЕДАЧІ
          else if (upload.status == UPLOAD_FILE_END) {
            _bt->printf("\n[OTA] TRANSFER ENDED. Total Size: %u bytes\n", upload.totalSize);
            
            if (Update.end(true)) { // true = встановити розмір відповідно до записаних даних
              _bt->println("[OTA] Firmware successfully written to flash.");
            } else {
              _bt->print("[OTA] ERROR at END: ");
              Update.printError(*_bt);
            }
          } 
          
          // 4. ПЕРЕРИВАННЯ З'ЄДНАННЯ (АБОРТ)
          else if (upload.status == UPLOAD_FILE_ABORTED) {
            _bt->println("\n[OTA] TRANSFER ABORTED BY BROWSER!");
            Update.end(); // Очищаємо пам'ять, щоб запобігти витокам
          }
        }
      );

      // --- ТРИГЕР ПРОШИВКИ AVR ---
      server.on("/flash_avr", HTTP_GET, [this]() {
         server.send(200, "text/plain", "Starting Flash...");
         shouldFlashAvr = true;
      });

      // --- КОМАНДА ВИХОДУ ---
      server.on("/exit", HTTP_GET, [this]() {
        server.send(200, "text/plain", "Bye");
        delay(500);
        stop();
      });
      
      server.on("/", HTTP_GET, [this]() {
        File file = LittleFS.open("/index.html", "r");
        if (!file) { 
            server.send(500, "text/plain", "index.html missing!"); 
            return; 
        }
        server.streamFile(file, "text/html");
        file.close();
      });
      // --- STATIC FILE SERVING (Це має бути В КІНЦІ!) ---
      // Це замінює всі ручні обробники для index.html, style.css тощо.
      // 1. Якщо запит "/", віддає "/index.html"
      // 2. Якщо запит "/image.png", шукає файл "/image.png" в LittleFS і віддає його.
      server.serveStatic("/", LittleFS, "/");
    }
};

#endif