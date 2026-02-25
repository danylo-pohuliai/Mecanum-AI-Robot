#ifndef COMMAND_PARSER_H
#define COMMAND_PARSER_H

#include <Arduino.h>
#include "BluetoothSerial.h"
#include <LittleFS.h>
#include "Chassis.h"
#include "WebInterface.h"
#include "AvrLink.h"

class CommandParser {
  private:
    BluetoothSerial* _bt;
    Chassis* _chassis;
    WebInterface* _web;
    AvrLink* _avr; // Потрібен для логування (щоб дістати lastRawPacket)

    String _commandBuffer = "";
    float _baseTargetSpeed = 4.5;

    // Логи
    bool _enableBTLog = false;
    bool _enableFileLog = false;
    int _packetCounter = 0;

  public:
    // Конструктор приймає посилання на всі основні вузли робота
    CommandParser(BluetoothSerial& bt, Chassis& chassis, WebInterface& web, AvrLink& avr) {
        _bt = &bt;
        _chassis = &chassis;
        _web = &web;
        _avr = &avr;
    }

    // Викликається постійно в loop()
    void handle() {
        // 1. Читання команд з Bluetooth
        if (_bt->available()) {
            char c = _bt->read();
            if (c == '\n' || c == '\r') {
                if (_commandBuffer.length() > 0) {
                    processCommand(_commandBuffer);
                    _commandBuffer = "";
                }
            } else {
                _commandBuffer += c;
            }
        }

        // 2. Логування (робиться тут, бо парсер відповідає за комунікацію з BT/Файлами)
        if (_avr->hasNewData) { // Перевіряємо, чи прийшов новий пакет (прапорець додамо в AvrLink)
            _avr->hasNewData = false;
            handleLogging();
        }
    }

  private:
    void processCommand(String cmd) {
        cmd.trim(); cmd.toUpperCase(); 

        if (cmd == "STOP") {
            _chassis->stop();
            _bt->println("STOPPED");
            return; 
        }

        // --- ЛОГИ В БЛЮТУЗ ---
        if (cmd == "LOGS 1" || cmd == "LOGS ON") {
            _enableBTLog = true;
            _bt->println("BT Logs: ON (every 5th packet)");
            return;
        }
        if (cmd == "LOGS 0" || cmd == "LOGS OFF") {
            _enableBTLog = false;
            _bt->println("BT Logs: OFF");
            return;
        }

        // --- ЛОГИ В ФАЙЛ ---
        if (cmd == "REC 1" || cmd == "REC ON") {
            _enableFileLog = true;
            _bt->println("File Rec: STARTED (/datalog.txt)");
            _bt->println("WARNING: May affect PID performance!");
            return;
        }
        if (cmd == "REC 0" || cmd == "REC OFF") {
            _enableFileLog = false;
            _bt->println("File Rec: STOPPED");
            return;
        }
        
        // --- ВИДАЛИТИ ЛОГ ФАЙЛ ---
        if (cmd == "DEL LOG") {
            if (LittleFS.exists("/datalog.txt")) {
                LittleFS.remove("/datalog.txt");
                _bt->println("Log file deleted.");
            } else {
                _bt->println("No log file found.");
            }
            return;
        }

        // --- РЕЖИМИ РОБОТИ ---
        if (cmd == "WIFI") {
            _chassis->stop();
            _web->start();
            _bt->println("Maintenance Mode STARTED. Motors disabled.");
            return;
        }
        if (cmd == "EXIT") {
            _web->stop();
            _chassis->stop();
            _bt->println("Maintenance Mode EXITED. Ready to drive.");
            return;
        }

        // --- НАЛАШТУВАННЯ PID (ЗАГАЛЬНІ) ---
        if (cmd.startsWith("P ")) { 
            float val = cmd.substring(2).toFloat();
            _chassis->setAllTunings(val, _chassis->pidFL.getI(), _chassis->pidFL.getD()); 
            _bt->printf("All Kp set to %.2f\n", val); return; 
        }
        if (cmd.startsWith("I ")) { 
            float val = cmd.substring(2).toFloat();
            _chassis->setAllTunings(_chassis->pidFL.getP(), val, _chassis->pidFL.getD()); 
            _bt->printf("All Ki set to %.2f\n", val); return; 
        }
        if (cmd.startsWith("D ")) { 
            float val = cmd.substring(2).toFloat();
            _chassis->setAllTunings(_chassis->pidFL.getP(), _chassis->pidFL.getI(), val); 
            _bt->printf("All Kd set to %.2f\n", val); return; 
        }
        // --- НАЛАШТУВАННЯ PID (ІНДИВІДУАЛЬНІ) ---
        // Front Left
        if (cmd.startsWith("PFL ")) { _chassis->pidFL.setTunings(cmd.substring(4).toFloat(), _chassis->pidFL.getI(), _chassis->pidFL.getD()); _bt->println("FL Kp OK"); return; }
        if (cmd.startsWith("IFL ")) { _chassis->pidFL.setTunings(_chassis->pidFL.getP(), cmd.substring(4).toFloat(), _chassis->pidFL.getD()); _bt->println("FL Ki OK"); return; }
        if (cmd.startsWith("DFL ")) { _chassis->pidFL.setTunings(_chassis->pidFL.getP(), _chassis->pidFL.getI(), cmd.substring(4).toFloat()); _bt->println("FL Kd OK"); return; }
        
        // Front Right
        if (cmd.startsWith("PFR ")) { _chassis->pidFR.setTunings(cmd.substring(4).toFloat(), _chassis->pidFR.getI(), _chassis->pidFR.getD()); _bt->println("FR Kp OK"); return; }
        if (cmd.startsWith("IFR ")) { _chassis->pidFR.setTunings(_chassis->pidFR.getP(), cmd.substring(4).toFloat(), _chassis->pidFR.getD()); _bt->println("FR Ki OK"); return; }
        if (cmd.startsWith("DFR ")) { _chassis->pidFR.setTunings(_chassis->pidFR.getP(), _chassis->pidFR.getI(), cmd.substring(4).toFloat()); _bt->println("FR Kd OK"); return; }

        // Rear Left
        if (cmd.startsWith("PRL ")) { _chassis->pidRL.setTunings(cmd.substring(4).toFloat(), _chassis->pidRL.getI(), _chassis->pidRL.getD()); _bt->println("RL Kp OK"); return; }
        if (cmd.startsWith("IRL ")) { _chassis->pidRL.setTunings(_chassis->pidRL.getP(), cmd.substring(4).toFloat(), _chassis->pidRL.getD()); _bt->println("RL Ki OK"); return; }
        if (cmd.startsWith("DRL ")) { _chassis->pidRL.setTunings(_chassis->pidRL.getP(), _chassis->pidRL.getI(), cmd.substring(4).toFloat()); _bt->println("RL Kd OK"); return; }
        
        // Rear Right
        if (cmd.startsWith("PRR ")) { _chassis->pidRR.setTunings(cmd.substring(4).toFloat(), _chassis->pidRR.getI(), _chassis->pidRR.getD()); _bt->println("RR Kp OK"); return; }
        if (cmd.startsWith("IRR ")) { _chassis->pidRR.setTunings(_chassis->pidRR.getP(), cmd.substring(4).toFloat(), _chassis->pidRR.getD()); _bt->println("RR Ki OK"); return; }
        if (cmd.startsWith("DRR ")) { _chassis->pidRR.setTunings(_chassis->pidRR.getP(), _chassis->pidRR.getI(), cmd.substring(4).toFloat()); _bt->println("RR Kd OK"); return; }

        // --- НАЛАШТУВАННЯ MIN_PWM (DEADZONE) ---
        // Команда "M 45" встановить 45 для всіх коліс
        if (cmd.startsWith("M ")) { 
            int val = cmd.substring(2).toInt();
            _chassis->setAllMinPWM(val);
            _bt->printf("All minPWM set to %d\n", val);
            return;
        }
        
        // Індивідуальні налаштування
        if (cmd.startsWith("MFL ")) { _chassis->pidFL.setMinPWM(cmd.substring(4).toInt()); _bt->println("FL minPWM OK"); return; }
        if (cmd.startsWith("MFR ")) { _chassis->pidFR.setMinPWM(cmd.substring(4).toInt()); _bt->println("FR minPWM OK"); return; }
        if (cmd.startsWith("MRL ")) { _chassis->pidRL.setMinPWM(cmd.substring(4).toInt()); _bt->println("RL minPWM OK"); return; }
        if (cmd.startsWith("MRR ")) { _chassis->pidRR.setMinPWM(cmd.substring(4).toInt()); _bt->println("RR minPWM OK"); return; }
        
        if (cmd.startsWith("K ")) { 
            int val = cmd.substring(2).toInt();
            _chassis->setAllKickPWM(val);
            _bt->printf("All kickPWM set to %d\n", val);
            return;
        }
        
        // --- ІНФО ---
        if (cmd == "I") { sendInfo(); return; }

        // --- ШВИДКІСТЬ ---
        if (cmd.startsWith("S")) {
            float newSpeed = cmd.substring(1).toFloat();
            _baseTargetSpeed = constrain(newSpeed, 0.0, 9.0);
            _bt->printf("Base Speed: %.1f\n", _baseTargetSpeed);
            return;
        }

        _bt->print("CMD: "); _bt->println(cmd);

        // --- РУХ ---
        float s = _baseTargetSpeed;
        if (cmd == "AF") _chassis->setTargets(s, s, s, s);
        else if (cmd == "AB") _chassis->setTargets(-s, -s, -s, -s);
        else if (cmd == "TL") _chassis->setTargets(-s, s, -s, s);
        else if (cmd == "TR") _chassis->setTargets(s, -s, s, -s);
        else if (cmd == "CL") _chassis->setTargets(-s, s, s, -s);
        else if (cmd == "CR") _chassis->setTargets(s, -s, -s, s);
        else if (cmd == "LUD") _chassis->setTargets(s, 0, 0, s);  
        else if (cmd == "RUD") _chassis->setTargets(0, s, s, 0); 
        else if (cmd == "LDD") _chassis->setTargets(-s, 0, 0, -s);
        else if (cmd == "RDD") _chassis->setTargets(0, -s, -s, 0);
        else _bt->println("Unknown Command");
    }

    void handleLogging() {
        _packetCounter++;
        
        if (_enableBTLog && (_packetCounter % 5 == 0)) {
            _bt->printf("[%lu] %s\n", millis(), _avr->lastRawPacket.c_str());
        }

        if (_enableFileLog) {
            File logFile = LittleFS.open("/datalog.txt", "a");
            if (logFile) {
                logFile.printf("%lu,%s\n", millis(), _avr->lastRawPacket.c_str());
                logFile.close();
            } else {
                _bt->println("Err: Log file open failed");
                _enableFileLog = false; 
            }
        }
        
        if (_packetCounter > 1000) _packetCounter = 0; 
    }

    void sendInfo() {
        _bt->println("\n=== TELEMETRY ===");
        _bt->println("[RAW]: " + _avr->lastRawPacket);
        _bt->printf("ACT: FL=%.1f FR=%.1f RL=%.1f RR=%.1f\n", _chassis->actualFL, _chassis->actualFR, _chassis->actualRL, _chassis->actualRR);
        _bt->printf("TGT: FL=%.0f FR=%.0f RL=%.0f RR=%.0f\n", _chassis->targetFL, _chassis->targetFR, _chassis->targetRL, _chassis->targetRR);
        _bt->println("=================");
        _bt->println("\n=== PID INFO ===");
        
        // ТЕПЕР ТУТ ВІДОБРАЖАЄТЬСЯ І МІНІМАЛЬНИЙ ШІМ (Літера M)
        _bt->printf("FL: P%.1f I%.1f D%.1f M%d\n", _chassis->pidFL.getP(), _chassis->pidFL.getI(), _chassis->pidFL.getD(), _chassis->pidFL.getMinPWM());
        _bt->printf("FR: P%.1f I%.1f D%.1f M%d\n", _chassis->pidFR.getP(), _chassis->pidFR.getI(), _chassis->pidFR.getD(), _chassis->pidFR.getMinPWM());
        _bt->printf("RL: P%.1f I%.1f D%.1f M%d\n", _chassis->pidRL.getP(), _chassis->pidRL.getI(), _chassis->pidRL.getD(), _chassis->pidRL.getMinPWM());
        _bt->printf("RR: P%.1f I%.1f D%.1f M%d\n", _chassis->pidRR.getP(), _chassis->pidRR.getI(), _chassis->pidRR.getD(), _chassis->pidRR.getMinPWM());
        _bt->println("================");
    }
};

#endif