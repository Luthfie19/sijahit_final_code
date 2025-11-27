/* 
 *  Nama Project    : Alat penghitung panjang dan waktu jahit
 *  bulid by        : INOROBO
 *  Date            : 22/07/24
 *  Revisi          : 18/02/25
 *  Version         : V.3.0
 *  Board           : Esp32 3.0.3
 *  Library         : 
 *     - LiquidCrystal_I2C.h V 1.0.7
 *     - RotaryEncoder.h (https://github.com/mathertel/RotaryEncoder)
 *     - SD.h
 *  Referensi file  : sensor_time_tusukan_PB_Rotary_hitungan_SD_card_TimeFile_T17.2.2
 * tools            
 *    Board                                 : ESP32 Dev Module
 *    upload Speed                          : "921600"
 *    CPU Frequency                         : "240MHz(WiFi/BT)"
 *    Flash Frequency                       :"80MHz"
 *    Flash Mode                            : QIO
 *    Flash Size                            : $MB (32Mb)
 *    Partition Scheme                      : Default 4MB with spiffs (1.2MB APP/1.5MB SPIFFS)
 *    CoreDebug Level                       : None
 *    PSRAM                                 : Disable
 *    Arduino Run on                        : Core 1
 *    Event Run On                          : core 1
 *    Erase All flash Before Skatch Upload  : Disable
 *    JTAG Adapter                          : Disable 
 *    Zigbee Mode                           : Disable
 *    Port                                  : COM4
 *    
 *    Programmer                            : AVRISP mkII
 *    
 *    PIN
 *    hall sensor     | 35  | 5v
 *    SD Card module  | CS  | Sck  | Mosi  | Miso
 *                    | 5   | 18   | 23    | 19
 *    LCD_4x20_I2C    | SDA | SCL
 *                    | 22  | 21
 *    Rotary Encoder  | CLK | DT  | SW
 *                    | 4   | 2   | 15
 *    PushButton      | PB1 | PB2 | PB3 | PB4 | PB5 | PB6 | PB7 | PB8 | PB9 |         PB10          | PB confirm
 *                    | 17  | 13  | 12  | 14  | 27  | 26  | 25  | 33  | 32  | 34(pullup electrical) |     16
 */
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <RotaryEncoder.h>
#include <EEPROM.h>
#include <SPI.h>
#include <SD.h>
#include <FS.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WiFiClientSecure.h>
#include <NTPClient.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <Preferences.h>
#include "time.h"
#include <ArduinoJson.h>

#define HALL_SENSOR_PIN 35  // Pin sensor Hall
#define LCD_ADDRESS 0x27     // Alamat LCD I2C
#define LCD_COLUMNS 20       // LCD 4x20 (4 baris, 20 kolom)
#define LCD_ROWS 4

LiquidCrystal_I2C lcd(LCD_ADDRESS, LCD_COLUMNS, LCD_ROWS);

// Konfigurasi WiFi
Preferences preferences;
WebServer server(80);
const char* WifiAP = "ESP32_Setup";
const char* PassAP = "12345678";
char ssid[32] = "";
char password[32] = "";
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 25200, 60000);
int cobalagi = 0;

//static WiFiClient client;
String storedUrl = "";
String serverUrl = "https://harjoyogroup.com/sensor/save_sewing_sensor.php"; // fallback default
HTTPClient http;
String Nama_Mesin = "MJA2001"; // MJ= Mesin Jahit, A2 = Jack A2, 001 = No mesin
String Nama_MesinBaru = "";
String KunciBaru = "";
String kunci = "f5011ca8621935dd4653e0e4982324da";

// variable hitungan
#define TIME_THRESHOLD 27  // Batas waktu antar deteksi dalam milidetik (0.28 detik)
#define RESET_TIMEOUT 2000 // Jika tidak ada magnet selama 2 detik, reset hitungan
double meter = 0.000;
double lastMeter = 0.000;
unsigned long lastElapsedTime = 0;
float a, b;
int tusukan = 0;
volatile float bahan_terpakai = 0.000;  // Total bahan yang terpakai dalam mm
volatile unsigned long lastDetectionTime = 0;
volatile unsigned long currentDetectionTime = 0;
volatile unsigned long timeDifference = 0;  // Waktu antar deteksi dalam milidetik
bool isFirstDetection = true;  // Flag untuk menandai deteksi pertama
unsigned long lastActivityTime = 0; // Waktu terakhir magnet terdeteksi
volatile unsigned long LDTS = 0;  // Waktu terakhir interrupt

//SD card
#define SD_CS 5  // Ganti dengan pin CS microSD yang digunakan
#define SAVE_BUTTON 16
#define LED_M 3
#define LED_H 1
int recordedHours, recordedMinutes, recordedSeconds, recordedHoursD, recordedMinutesD, recordedSecondsD;
unsigned long lastDetectionTime1 = 0; // Waktu terakhir sensor aktif
const unsigned long SENSOR_TIMEOUT = 3000; // 3 detik (3000 ms)
SemaphoreHandle_t sdCardMutex, lcdSemaphore;
String currentFileName = "";

// Variabel stopwatch
volatile bool magnetDetected = false;
bool isMagnetActive = false;  // Status magnet (terdeteksi atau tidak)
unsigned long startTime = 0;
unsigned long elapsedTime = 0;
volatile int Switch = 0;
bool isRunning = false; // Flag untuk memastikan waktu hanya dihitung ketika magnet terdeteksi

//downtime
unsigned long startTimeD = 0;
unsigned long elapsedTimeD = 0;
bool isRunningD = false;
bool flagD = false;
unsigned long secondsD, minutesD, hoursD ;
int tmr;

// Konfigurasi pin pushbutton
#define CONFIG_BUTTON 34  // misalnya gunakan GPIO 34
const int buttonPins[10] = {17, 13, 12, 14, 27, 26, 25, 33, 32, 34};
char typeStorage[10][12];            // buffer karakter hasil load Preferences
const char* type[10];                // pointer ke tiap buffer
const char* defaultNames[10] = {     // default jika belum pernah disimpan
  "Pet", "TD", "SD", "LB", "Lab", "PsgV", "LM", "TV", "JT", "PT"
};
//const char* type[10] = {"Pet", "TD", "SD", "LB", "Lab", "PsgV", "LM", "TV", "JT", "PT"};
/*
    PET                       Lab  = Label            JT = Jahit Tali
    TD = Tindes Depan         PsgV = Pasang Variasi   PT = Pasang Tali
    SD = Sambungan Depan      LM   = Jahit LM
    LB = Lipat Bawah          TV   = Tindes Variasi
*/
bool buttonState[10] = {false};
const int debounceDelay = 50;
int selectedButton = -1;
unsigned long lastDebounceTime[10] = {0};
const char* c; // Default nilai a
int buttonPressCount[10] = {0}; // Array untuk menyimpan jumlah tekan tombol

// Pin Rotary Encoder
#define CLK 2
#define DT 4
#define SW 15

// Inisialisasi Rotary Encoder
RotaryEncoder encoder(CLK, DT);
int lastPosition = 0;

// Data pilihan a(lambat) dan b (cepat)
const float selection[20][2] = {
  {1.0, 1.0}, {1.25, 1.25}, {1.5, 1.5}, {1.75, 1.75}, {2.0, 2.0},
  {2.25, 2.25}, {2.5, 2.5}, {2.75, 2.75}, {3.0, 3.0}, {3.25, 3.25},
  {3.5, 3.5}, {3.75, 3.75}, {4.0, 4.0}, {4.25, 4.25}, {4.5, 4.5},
  {4.75, 4.75}, {5.0, 5.0}
};

int selectedIndex = 0; // Index pilihan saat ini
bool buttonPressed = false; // Status tombol switch

// Task Handles
TaskHandle_t TaskSensor, TaskStopwatch, TaskDownTime, TaskDisplay, TaskRotary, TaskSendData, TaskAutoSave, SDtask;

void loadTypes() {
  for (int i = 0; i < 10; i++) {
    String key = "type" + String(i);
    String val = preferences.getString(key.c_str(), defaultNames[i]);
    val.trim();  // hilangkan spasi di akhir kalau ada
    strncpy(typeStorage[i], val.c_str(), sizeof(typeStorage[i]) - 1);
    typeStorage[i][sizeof(typeStorage[i]) - 1] = '\0';  // null terminator
    type[i] = typeStorage[i];  // arahkan pointer ke buffer
  }
}

// 🔹 simulasi Rotary Encoder
void IRAM_ATTR readEncoder() {
  encoder.tick();
}

// 🔹 Simulasi Interrupt Sensor
void IRAM_ATTR detectMagnet() {
  magnetDetected = true;
  Switch = 1; // Aktifkan stopwatch hanya sekali
  flagD = true;
  LDTS = millis(); // Simpan waktu deteksi terakhir
}

// 🔹 Fungsi Hitungan (Placeholder)
void hitungan() {
  currentDetectionTime = millis();
  timeDifference = currentDetectionTime - lastDetectionTime;  // Hitung waktu antar deteksi

  if (millis() - lastActivityTime >= RESET_TIMEOUT) {
    isFirstDetection = true;
  }

  // Abaikan deteksi pertama
  if (isFirstDetection) {
    isFirstDetection = false;  // Setelah pertama kali dilewati, ubah flag ke false
  } else {
    // Pilih panjang bahan berdasarkan waktu antar deteksi
    float panjang_per_putaran = (timeDifference >= TIME_THRESHOLD) ? a : b;

    // Tambahkan panjang bahan langsung ke bahan_terpakai (dalam mm)
    bahan_terpakai += panjang_per_putaran;

    // Konversi ke meter
    meter = bahan_terpakai / 1000;
  }
  lastDetectionTime1 = millis(); // Update waktu terakhir sensor mendeteksi
  lastDetectionTime = currentDetectionTime;  // Simpan waktu terakhir untuk perhitungan selanjutnya
  lastActivityTime = millis(); // Update waktu aktivitas terakhir

}

// 🔹 Fungsi Sensor (Core 1, Prioritas 1)
void Task_Sensor(void *pvParameters) {
  while (1) {
    if (magnetDetected) {
      hitungan();
      magnetDetected = false;
    }
    if (Switch == 1) {
      if (millis() - LDTS > 500) {
        Switch = 0;
        isRunning = false;
      }
    }
    vTaskDelay(1);
  }
}

// 🔹 Fungsi Stopwatch (Core 1, Prioritas 1)
void Task_Stopwatch(void *pvParameters) {
  while (1) {
    if (Switch == 1) {
      // Jika magnet terdeteksi, update waktu
      if (!isRunning) {
        isRunning = true; // Mulai stopwatch
        isRunningD = false;
        startTime = millis() - elapsedTime; // Set waktu mulai
        if (xSemaphoreTake(lcdSemaphore, portMAX_DELAY) == pdTRUE) {
          lcd.setCursor(15, 0);
          lcd.print("    ");
          lcd.setCursor(16, 2);
          lcd.print("    ");
          digitalWrite(LED_M, HIGH);
          digitalWrite(LED_H, LOW);
          xSemaphoreGive(lcdSemaphore);
        }
      }
      if (isRunning) {
        elapsedTime = millis() - startTime;
      }
    }
    vTaskDelay(1);
  }
}

// 🔹 Fungsi Stopwatch (Core 1, Prioritas 1)
void Task_DownTime(void *pvParameters) {
  while (1) {
    //program downtime
    if (Switch == 0) {
      if (!isRunningD) {
        isRunningD = true;
        startTimeD = millis() - elapsedTimeD;
      }
      if (isRunningD) {
        elapsedTimeD = millis() - startTimeD;
      }
    }
    secondsD = elapsedTimeD / 1000;
    minutesD = secondsD / 60;
    hoursD = minutesD / 60;
    secondsD %= 60;
    minutesD %= 60;
    recordedHoursD = hoursD;
    recordedMinutesD = minutesD;
    recordedSecondsD = secondsD;
    vTaskDelay(1);
  }
}

// 🔹 Fungsi Display (Core 1, Prioritas 4)
void Task_Display(void *pvParameters) {
  while (1) {
    if (millis() - lastActivityTime >= RESET_TIMEOUT) {
      isFirstDetection = true;
    }

    unsigned long seconds = elapsedTime / 1000;
    unsigned long minutes = seconds / 60;
    unsigned long hours = minutes / 60;
    seconds %= 60;
    minutes %= 60;

    recordedHours = hours;
    recordedMinutes = minutes;
    recordedSeconds = seconds;

    static int prevHours = -1, prevMinutes = -1, prevSeconds = -1;
    if (prevHours != hours || prevMinutes != minutes || prevSeconds != seconds) {
      lcd.setCursor(0, 0);
      lcd.print("Waktu: ");
      lcd.print(hours);
      lcd.print(":");
      if (minutes < 10) lcd.print("0");
      lcd.print(minutes);
      lcd.print(":");
      if (seconds < 10) lcd.print("0");
      lcd.print(seconds);

      prevHours = hours;
      prevMinutes = minutes;
      prevSeconds = seconds;
    }

    static float prevMeter = -1.0;
    if (prevMeter != meter) {
      lcd.setCursor(0, 1);
      lcd.print("Hasil: ");
      lcd.print(meter, 3);
      lcd.print(" M ");

      prevMeter = meter;
    }


    static String prevC = "";
    if (prevC != String(c)) {
      lcd.setCursor(0, 2);
      lcd.print("Type: ");
      lcd.print(c);
      lcd.print("     ");

      prevC = c;
    }

    button();

    vTaskDelay(1);
  }
}

// 🔹 Fungsi update display
void updateDisplay() {
  lcd.setCursor(0, 3);
  lcd.print("Kerapatan:");
  lcd.print(selection[selectedIndex][0], 2);
}

// 🔹 Fungsi Rotary Encoder (Core 0, Prioritas 2)
void Task_Rotary(void *pvParameters) {
  pinMode(SW, INPUT_PULLUP);

  while (1) {
    int newPosition = encoder.getPosition();

    if (newPosition != lastPosition) {
      selectedIndex = constrain(newPosition, 0, 19);
      updateDisplay();
      lastPosition = newPosition;
    }

    if (digitalRead(SW) == LOW && !buttonPressed) {
      buttonPressed = true;
      saveToEEPROM(selectedButton, selectedIndex);
      a = selection[selectedIndex][0];
      b = selection[selectedIndex][1];

      lcd.setCursor(14, 3);
      lcd.print("(");
      lcd.print(a, 2);
      lcd.print(")");
    }

    if (digitalRead(SW) == HIGH) {
      buttonPressed = false;
    }
    vTaskDelay(5);
  }
}

// 🔹 Fungsi Button
void button() {
  for (int i = 0; i < 10; i++) {
    if (digitalRead(buttonPins[i]) == LOW) { // Tombol ditekan
      if (millis() - lastDebounceTime[i] > debounceDelay) { // Hindari bouncing
        lastDebounceTime[i] = millis(); // Reset debounce timer

        // Simpan ke EEPROM setiap kali tombol ditekan, baik ada perubahan atau tidak
        if (selectedButton != i) {
          selectedButton = i;
          saveToEEPROM(selectedButton, selectedIndex); // Simpan nama tombol ke EEPROM
        }
        c = type[i];
      }
    }
  }
}

// 🔹 Fungsi Akses point wifi
void setupAP() {
  WiFi.disconnect(true);     // jaga-jaga, putus koneksi sebelumnya
  WiFi.mode(WIFI_AP_STA);        // ini WAJIB agar AP aktif
  WiFi.softAP(WifiAP, PassAP);
  server.on("/", HTTP_GET, []() {
    String html = R"rawliteral(
  <!DOCTYPE html>
  <html>
  <head>
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Pengaturan ESP32</title>
    <style>
      body {
        font-family: Arial, sans-serif;
        display: flex;
        flex-direction: column;
        justify-content: center;
        align-items: center;
        min-height: 100vh;
        margin: 0;
        padding: 20px;
        background-color: #f0f0f0;
        box-sizing: border-box;
      }
      h2 {
        margin-bottom: 40px;
        text-align: center;
      }
      button {
        width: 100%;
        max-width: 220px;
        height: 50px;
        margin: 10px;
        font-size: 18px;
        background-color: #4CAF50;
        color: white;
        border: none;
        border-radius: 8px;
        cursor: pointer;
        box-shadow: 2px 2px 6px rgba(0,0,0,0.2);
      }
      button:hover {
        background-color: #45a049;
      }
      .footer {
        margin-top: auto;
        padding-top: 40px;
        color: #aaa;
        font-size: 14px;
        text-align: center;
      }
      .footer .brand {
        color: orange;
        font-weight: bold;
        display: block;
        margin-top: 4px;
        font-size: 16px;
      }
    </style>
  </head>
  <body>
    <h2>Pengaturan ESP32 Mesin Jahit</h2>
    <button onclick="location.href='/wifi'">WiFi Setting</button>
    <button onclick="location.href='/config'">Config Setting</button>
    <button onclick="location.href='/restart'">OK & Restart</button>

    <div class="footer">
      <span>Created by</span><br>
      <span class="brand">INOROBO</span>
    </div>
  </body>
  </html>
  )rawliteral";
    server.send(200, "text/html", html);
  });

  server.on("/wifi", HTTP_GET, []() {
    String lastSSID = preferences.getString("ssid", "");
    String html = R"rawliteral(
  <!DOCTYPE html>
  <html>
  <head>
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>WiFi Setting</title>
    <style>
      * {
        box-sizing: border-box;
      }
      body {
        font-family: Arial, sans-serif;
        padding: 20px;
        background-color: #f0f0f0;
        margin: 0;
      }
      h2 {
        text-align: center;
      }
      input[type="text"], input[type="password"] {
        width: 100%;
        padding: 10px;
        margin-bottom: 10px;
        border: 1px solid #ccc;
        border-radius: 4px;
      }
      .password-wrapper {
        display: flex;
        align-items: center;
        margin-bottom: 10px;
      }
      .toggle-password {
        margin-left: 10px;
        padding: 8px 12px;
        font-size: 14px;
        cursor: pointer;
        background-color: #ddd;
        border: none;
        border-radius: 4px;
      }
      .button-container {
        display: flex;
        justify-content: space-between;
        margin-top: 20px;
      }
      input[type="submit"],
      .cancel-button {
        flex: 1;
        padding: 10px 20px;
        background-color: #4CAF50;
        color: white;
        border: none;
        border-radius: 4px;
        cursor: pointer;
        margin: 0 5px;
      }
      .cancel-button {
        background-color: #888;
      }
      input[type="submit"]:hover {
        background-color: #45a049;
      }
      .cancel-button:hover {
        background-color: #777;
      }
      .footer {
        margin-top: 40px;
        color: #aaa;
        font-size: 14px;
        text-align: center;
      }
      .footer .brand {
        color: orange;
        font-weight: bold;
        display: block;
        margin-top: 4px;
        font-size: 16px;
      }
    </style>
  </head>
  <body>
    <h2>WiFi Setting</h2>
    <form action='/save_wifi' method='post'>
      SSID:<br>
      <input name='ssid' type='text' value=")rawliteral" + lastSSID + R"rawliteral("><br> 
      Password:<br>
      <div class="password-wrapper">
        <input name='password' type='password' id='passwordInput'>
        <button type="button" class='toggle-password' onclick='togglePassword()' id="toggleBtn">Tampilkan</button>
      </div><br>
      <div class="button-container">
        <input type='submit' value='Simpan WiFi'>
        <button type='button' class='cancel-button' onclick="window.location.href='/'">Batal</button>
      </div>
    </form>

    <script>
      function togglePassword() {
        var input = document.getElementById("passwordInput");
        var toggle = document.getElementById("toggleBtn");
        if (input.type === "password") {
          input.type = "text";
          toggle.textContent = "Sembunyikan";
        } else {
          input.type = "password";
          toggle.textContent = "Tampilkan";
        }
      }
    </script>
    <div class="footer">
      <span>Created by</span><br>
      <span class="brand">INOROBO</span>
    </div>
  </body>
  </html>
  )rawliteral";

    server.send(200, "text/html", html);
  });

  server.on("/save_wifi", HTTP_POST, []() {
    String ssid = server.arg("ssid");
    String pass = server.arg("password");
    preferences.putString("ssid", ssid);
    preferences.putString("password", pass);

    String redirectHTML = "<html><head><meta http-equiv='refresh' content='2; url=http://" + WiFi.softAPIP().toString() + "/' /></head>"
                          "<body><h3>Sukses! Mengalihkan kembali...</h3></body></html>";

    server.send(200, "text/html", redirectHTML);
  });

  server.on("/config", HTTP_GET, []() {
    String savedUrl = preferences.getString("server_url", serverUrl);
    String savedAppkey = preferences.getString("kunci", kunci);   // 🔹 ambil appkey tersimpan
    String savedNama = preferences.getString("Nama_Mesin", Nama_Mesin);   // 🔹 ambil appkey tersimpan

    String html = R"rawliteral(
  <!DOCTYPE html>
  <html>
  <head>
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Config Setting</title>
    <style>
    * {
        box-sizing: border-box;
      }
      body {
        font-family: Arial, sans-serif;
        padding: 20px;
        background-color: #f0f0f0;
        margin: 0;
      }
      h2 {
        text-align: center;
      }
      input[type="text"] {
        width: 100%;
        padding: 10px;
        margin-bottom: 10px;
        border: 1px solid #ccc;
        border-radius: 4px;
      }
      .button-group {
        display: flex;
        justify-content: space-between;
        margin-top: 20px;
      }
      input[type="submit"],
      .cancel-button {
        flex: 1;
        padding: 10px 20px;
        margin: 0 5px;
        font-size: 16px;
        border: none;
        border-radius: 4px;
        cursor: pointer;
      }
      input[type="submit"] {
        background-color: #4CAF50;
        color: white;
      }
      input[type="submit"]:hover {
        background-color: #45a049;
      }
      .cancel-button {
        background-color: #888;
        color: white;
      }
      .cancel-button:hover {
        background-color: #777;
      }
      .footer {
        margin-top: 40px;
        color: #aaa;
        font-size: 14px;
        text-align: center;
      }
      .footer .brand {
        color: orange;
        font-weight: bold;
        display: block;
        margin-top: 4px;
        font-size: 16px;
      }
    </style>
  </head>
  <body>
    <h2>Config Setting</h2>
    <form action="/save_config" method="post">
        <label>Nama Mesin:</label>
        <input type="text" name="Nama_Mesin" value=")rawliteral" + Nama_Mesin + R"rawliteral("><br>
        <label>API :</label>
        <input type="text" name="server_url" value=")rawliteral" + savedUrl + R"rawliteral("><br>
        <label>AppKey :</label>
        <input type="text" name="kunci" value=")rawliteral" + savedAppkey + R"rawliteral("><br>
  )rawliteral";

    // Tambahkan input field dan isi default dari preferences
    for (int i = 0; i < 10; i++) {
      String key = "type" + String(i);
      String val = preferences.getString(key.c_str(), defaultNames[i]);
      html += "Jenis " + String(i + 1) + ": <input type='text' name='type" + String(i) + "' value='" + val + "'><br>";
    }

    html += R"rawliteral(
      <div class="button-group">
        <input type='submit' value='Simpan'>
        <button type='button' onclick="location.href='/'">Batal</button>
      </div>
    </form>
    <div class="footer">
      <span>Created by</span><br>
      <span class="brand">INOROBO</span>
    </div>
  </body>
  </html>
  )rawliteral";

    server.send(200, "text/html", html);
  });


  server.on("/save_config", HTTP_POST, []() {
    String newUrl = server.arg("server_url");
    preferences.putString("server_url", newUrl);

    String newAppkey = server.arg("kunci");              // 🔹 ambil dari form
    preferences.putString("kunci", newAppkey);           // 🔹 simpan ke preferences
    
    String newNama_Mesin = server.arg("Nama_Mesin");              // 🔹 ambil dari form
    preferences.putString("Nama_Mesin", newNama_Mesin);           // 🔹 simpan ke preferences

    for (int i = 0; i < 10; i++) {
      String val = server.arg("type" + String(i));
      preferences.putString(("type" + String(i)).c_str(), val);
    }

    String redirectHTML = "<html><head><meta http-equiv='refresh' content='2; url=http://" + WiFi.softAPIP().toString() + "/' /></head>"
                          "<body><h3>Sukses! Mengalihkan kembali...</h3></body></html>";

    server.send(200, "text/html", redirectHTML);
  });

  server.on("/restart", HTTP_GET, []() {
    server.send(200, "text/plain", "ESP akan restart...");
    delay(1000);
    ESP.restart();
  });
  server.begin();

  String ipAddress = WiFi.softAPIP().toString();
  Serial.print("AP IP Address: ");
  Serial.println(ipAddress);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("AP Mode Active");
  lcd.setCursor(0, 1);
  lcd.print("IP: ");
  lcd.print(ipAddress);
  lcd.setCursor(0, 2);
  lcd.print("wifi : ");
  lcd.print(WifiAP);
  lcd.setCursor(0, 3);
  lcd.print("Pass : ");
  lcd.print(PassAP);
}

// 🔹 Fungsi Setup
void setupWiFi() {
  preferences.begin("wifi", false);
  String savedSSID = preferences.getString("ssid", "");
  String savedPassword = preferences.getString("password", "");

  if (digitalRead(CONFIG_BUTTON) == LOW) {
    setupAP();
    while (true) server.handleClient();
  }
  else if (savedSSID.length() == 0) {
    Serial.println("No WiFi credentials found, starting AP mode...");
    setupAP();
    while (true) server.handleClient();
  }
  else {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Connecting to Wifi");
    lcd.setCursor(0, 1);
    lcd.print(savedSSID);
    delay(2000);
    lcd.clear();
    Serial.print("Connecting to WiFi: ");
    Serial.println(savedSSID);
    WiFi.begin(savedSSID.c_str(), savedPassword.c_str());

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
      delay(500);
      Serial.print(".");
      attempts++;
      lcd.setCursor(0, 0);
      lcd.print("Menyambungkan");
    }

    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("\nWiFi Connected!");

      String ipAddress = WiFi.localIP().toString();
      Serial.print("IP Address: ");
      Serial.println(ipAddress);

      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("WiFi Connected!");
      lcd.setCursor(0, 1);
      lcd.print("IP: ");
      lcd.print(ipAddress);
      delay(2000);
      lcd.clear();
    } else {
      lcd.setCursor(0, 0);
      lcd.print("Menghubungkan...");
      Serial.println("\nWiFi Failed! Starting AP Mode...");
      setupAP();
      while (true) server.handleClient();
    }
  }
  lcd.clear();
  timeClient.begin();
}


// 🔹 Fungsi Save EEFROM
void saveToEEPROM(int buttonIndex, int rotaryIndex) {
  EEPROM.put(0, buttonIndex);    // Simpan button
  EEPROM.put(sizeof(int), rotaryIndex); // Simpan selectedIndex
  EEPROM.commit();
}

// 🔹 Fungsi Read EEFROM
void readFromEEPROM() {
  int buttonIndex, rotaryIndex;
  EEPROM.get(0, buttonIndex);
  EEPROM.get(sizeof(int), rotaryIndex);

  // Validasi agar tidak ada data korupsi
  if (buttonIndex < 0 || buttonIndex >= 10) buttonIndex = 0;
  if (rotaryIndex < 0 || rotaryIndex >= 19) rotaryIndex = 0;

  selectedButton = buttonIndex;
  selectedIndex = rotaryIndex;
  a = selection[selectedIndex][0];  // Ambil nilai dari EEPROM, bukan dari rotary
  b = selection[selectedIndex][1];
}

String getFormattedTime() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    Serial.println("Failed to obtain time");
    return "00:00:00";
  }
  char timeStr[9];
  sprintf(timeStr, "%02d:%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
  return String(timeStr);
}

String getFileName() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    return "/default.txt";  // Gunakan path absolut
  }
  char fileName[20];
  sprintf(fileName, "/%02d%02d%02d.txt", timeinfo.tm_year % 100, timeinfo.tm_mon + 1, timeinfo.tm_mday);
  return String(fileName);
}

void readFile(fs::FS &fs, const char *path) {
  Serial.printf("Reading file: %s\n", path);

  File file = fs.open(path);
  if (!file) {
    Serial.println("Failed to open file for reading");
    return;
  }

  Serial.print("Read from file: ");
  while (file.available()) {
    Serial.write(file.read());
  }
  file.close();
}

void readFileContent(File &file, String &output) {
  output = "";
  while (file.available()) {
    output += (char)file.read();
  }
}

void writeFile(fs::FS &fs, const char *path, const char *message) {
  Serial.printf("Writing file: %s\n", path);

  File file = fs.open(path, FILE_WRITE);
  if (!file) {
    Serial.println("Failed to open file for writing");
    return;
  }

  if (file.println(message)) {
    Serial.println("File written successfully");
  } else {
    Serial.println("File write failed");
  }
  file.close();
}

void appendFile(fs::FS &fs, const char *path, const char *message) {
  Serial.printf("Appending to file: %s\n", path);

  File file = fs.open(path, FILE_APPEND);
  if (!file) {
    Serial.println("Failed to open file for appending");
    return;
  }
  if (file.print(message)) {
    Serial.println("Message appended");
  } else {
    Serial.println("Append failed");
  }
  file.close();
}

void deleteFile(fs::FS &fs, const String &path) {
  Serial.println("Deleting file: " + path);
  if (fs.remove(path.c_str())) {
    Serial.println("File deleted");
  } else {
    Serial.println("Delete failed");
  }
}

void deleteAllInDirectory(File dir) {
  while (true) {
    File entry = dir.openNextFile();
    if (!entry) {
      break;
    }

    String path = String(entry.name());
    if (entry.isDirectory()) {
      Serial.print("📂 Menghapus folder: ");
      Serial.println(path);
      deleteAllInDirectory(entry);   // Hapus isi folder
      SD.rmdir(path.c_str());        // Hapus foldernya
    } else {
      Serial.print("🗑️ Menghapus file: ");
      Serial.println(path);
      SD.remove(path.c_str());       // Hapus file
    }
    entry.close();
    delay(1);  // biar gak trigger WDT
  }
}

void listFilesInDirectory(File dir, int numTabs = 0) {
  while (true) {
    File entry = dir.openNextFile();
    if (!entry) {
      break; // Tidak ada file lagi dalam folder
    }

    for (int i = 0; i < numTabs; i++) {
      Serial.print("\t"); // Memberikan indentasi
    }
    Serial.print(entry.name());
    if (entry.isDirectory()) {
      Serial.println("/");
      listFilesInDirectory(entry, numTabs + 1); // Rekursi untuk membaca sub-folder
    } else {
      Serial.print("\tSize: ");
      Serial.println(entry.size());
    }
    entry.close();
  }
}

bool waitForSDCard() {
  int konfirmasi = 17;
  pinMode(konfirmasi, INPUT_PULLUP);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("SD Card gagal!");
  lcd.setCursor(0, 1);
  lcd.print("Masukkan SD Card");
  lcd.setCursor(0, 2);
  lcd.print("Jika Sudah Tekan 1");

  while (true) {
    if (digitalRead(konfirmasi) == LOW) {
      // Tombol ditekan → user minta cek ulang SD
      delay(200); // debounce sederhana

      if (SD.begin(SD_CS)) {
        Serial.println("SD Card berhasil setelah coba ulang");
        delay(1000);
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("SD Card OK!");
        delay(1000);
        return true;
      } else {
        Serial.println("SD Card masih gagal");
        lcd.setCursor(0, 3);
        lcd.print("Gagal. Coba lagi.");
        delay(1000);
        lcd.clear();
      }

      // Tunggu tombol dilepas sebelum lanjut
      while (digitalRead(konfirmasi) == LOW) {
        delay(10);
      }
    }

    vTaskDelay(10); // jika FreeRTOS, beri delay agar tidak 100% CPU
  }
}

void Task_SyncTime() {
  // Sinkronisasi waktu dari NTP (UTC+7 untuk WIB)
  configTime(7 * 3600, 0, "pool.ntp.org");
  Serial.println("Menunggu sinkronisasi waktu...");
  delay(2000);
  struct tm timeinfo;
  while (!getLocalTime(&timeinfo) && cobalagi < 5) {
    Serial.println("Gagal mendapatkan waktu dari NTP!");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Gagal mendapatkan");
    lcd.setCursor(0, 1);
    lcd.print("waktu");
    lcd.setCursor(0, 2);
    lcd.print("mencoba kembali! ");
    lcd.print (cobalagi);
    lcd.print ("/5");
    delay(2000);
    cobalagi++;
  }
  if (getLocalTime(&timeinfo)) {
    Serial.println("Waktu berhasil diperoleh dari NTP.");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Waktu berhasil");
    lcd.setCursor(0, 1);
    lcd.print("diperoleh");
    delay(2000);
  } else {
    Serial.println("Gagal total, menggunakan default.txt");
  }

  String filePath = getFileName();
  const char *path = filePath.c_str();
  lcd.clear();
  Serial.print("Nama file yang digunakan: ");
  Serial.println(path);
  lcd.setCursor(0, 0);
  lcd.print("Nama file digunakan:");
  lcd.setCursor(0, 1);
  lcd.print(path);
  delay(2000);
  lcd.clear();

  // Cek apakah SD Card terdeteksi
  if (!SD.begin(SD_CS)) {
    waitForSDCard();
  } else {
    Serial.println("SD Card siap.");

    if (!SD.exists(path)) {
      Serial.println("File belum ada, akan dibuat dan ditulis header.");
      lcd.setCursor(0, 0);
      lcd.print("membuat file: ");
      lcd.setCursor(0, 1);
      lcd.print(path);

      String header = "Jenis Pekerjaan; Waktu Pekerjaan; Meter; Kerapatan; Down Time;";
      for (int i = 0; i < 10; i++) {
        header += " " + String(type[i]) + ";";
      }
      header += "\n";

      writeFile(SD, path, header.c_str());
    } else {
      Serial.println("File sudah ada, tidak perlu membuat header.");
    }
  }
  delay (2000);
  lcd.clear();
}

void Task_AutoSave(void *pvParameters) {
  for (;;) {
    // Periksa apakah waktu DAN meter berubah
    bool waktuMeterBerubah = (elapsedTime != lastElapsedTime && meter != lastMeter);

    if (waktuMeterBerubah) { // pastikan masih ditekan
      if (digitalRead(SAVE_BUTTON) == LOW) {   // tombol ditekan
        vTaskDelay(50 / portTICK_PERIOD_MS);   // debounce singkat
        buttonPressCount[selectedButton]++;
        Serial.println("⏳ Tombol Save ditekan, menyimpan data ke SD Card...");

        if (xSemaphoreTake(sdCardMutex, portMAX_DELAY)) {
          saveToSD(); // Simpan data ke SD Card
          makedata(kunci, Nama_Mesin, c,
                   recordedHours, recordedMinutes, recordedSeconds,
                   meter, a, selectedButton,
                   recordedHoursD, recordedMinutesD, recordedSecondsD);

          if (xSemaphoreTake(lcdSemaphore, portMAX_DELAY) == pdTRUE) {
            lcd.setCursor(16, 2);
            lcd.print("(S)");
            digitalWrite(LED_M, LOW);
            digitalWrite(LED_H, HIGH);
            xSemaphoreGive(lcdSemaphore);
          }

          Serial.println("Kunci akses Simpan file sudah dikembalikan");
          xSemaphoreGive(sdCardMutex);
        }

        Serial.println("✅ Save selesai.");
        // tunggu tombol dilepas supaya tidak dobel simpan
        while (digitalRead(SAVE_BUTTON) == LOW) {
          vTaskDelay(10 / portTICK_PERIOD_MS);
        }
      }
    }

    vTaskDelay(50 / portTICK_PERIOD_MS); // polling tombol tiap 50ms
  }
}

// Fungsi Save ke SD Card (format mirip makedata)
void saveToSD() {
  String filePath = getFileName();
  const char *path = filePath.c_str(); // Konversi String ke const char*

  // 🔹 Ambil tanggal dari nama file
  String fileName = getFileName();   // contoh: "/250826.txt"
  fileName.replace("/", "");         // jadi "250826.txt"
  fileName.replace(".txt", "");      // jadi "250826"

  String dateFormatted = "20" + fileName.substring(0, 2) + "-" +
                         fileName.substring(2, 4) + "-" +
                         fileName.substring(4, 6);

  // 🔹 Ambil waktu sekarang (pakai NTP / RTC)
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    Serial.println("Failed to obtain time");
    return;
  }
  char currentTime[9];
  strftime(currentTime, sizeof(currentTime), "%H:%M:%S", &timeinfo);

  // Buffer untuk menyimpan pesan
  char message[256];
  int length = 0;

  // Format mirip makedata: date, time, jobType, work_time, down_time, meter, density
  length += snprintf(message + length, sizeof(message) - length,
                     "%s; %s; %s; %02d:%02d:%02d; %02d:%02d:%02d; %.3f; %.1f",
                     dateFormatted.c_str(), currentTime, c,
                     recordedHours, recordedMinutes, recordedSeconds,
                     recordedHoursD, recordedMinutesD, recordedSecondsD,
                     meter, a);

  // Tambahkan jumlah tekanan tombol
  for (int i = 0; i < 10; i++) {
    length += snprintf(message + length, sizeof(message) - length, "; %d", buttonPressCount[i]);
  }

  // Baris baru
  length += snprintf(message + length, sizeof(message) - length, "\n");

  // Simpan data ke SD
  appendFile(SD, path, message);
}


// 🔹 Fungsi untuk pengiriman ke Web
void makedata(String appkey, String machine_id , String jobType, int hours, int minutes, int seconds, float meter, float density, int selectedButton, int hoursD, int minutesD, int secondsD) {
  // Buat objek JSON
  StaticJsonDocument<256> jsonDoc;
  jsonDoc["appkey"] = appkey;

  // 🔹 Tambahkan tanggal dari getFileName()
  String fileName = getFileName();      // contoh: "/250826.txt"
  fileName.replace("/", "");            // jadi "250826.txt"
  fileName.replace(".txt", "");         // jadi "250826"

  // Ubah ke format YYYY-MM-DD
  String dateFormatted = "20" + fileName.substring(0, 2) + "-" +
                         fileName.substring(2, 4) + "-" +
                         fileName.substring(4, 6);

  jsonDoc["date"] = dateFormatted;      // contoh hasil: "2025-08-26"

  // 🔹 Ambil waktu sekarang (pakai NTP / RTC)
  struct tm timeinfo;
  if (getLocalTime(&timeinfo)) {
    char currentTime[9];
    strftime(currentTime, sizeof(currentTime), "%H:%M:%S", &timeinfo);
    jsonDoc["time"] = currentTime;      // contoh hasil: "14:32:10"
  } else {
    jsonDoc["time"] = "00:00:00";       // fallback kalau gagal ambil waktu
  }

  jsonDoc["machine_id"] = machine_id;
  jsonDoc["job_type"] = jobType;

  // Format waktu kerja HH:MM:SS
  char workTime[9];
  snprintf(workTime, sizeof(workTime), "%02d:%02d:%02d", hours, minutes, seconds);
  jsonDoc["work_time"] = workTime;

  jsonDoc["material_used"] = meter;
  jsonDoc["density"] = density;

  // langsung simpan nomor tombol yang dipilih (1–10)
  jsonDoc["button_presses"] = selectedButton + 1;
  // +1 karena array biasanya 0–9, tapi kamu mau 1–10

  char downTime[9];
  snprintf(downTime, sizeof(downTime), "%02d:%02d:%02d", hoursD, minutesD, secondsD);
  jsonDoc["down_time"] = downTime;

  // Konversi JSON ke string
  String jsonString;
  serializeJson(jsonDoc, jsonString);

  Serial.print("Saving JSON: ");
  Serial.println(jsonString);
  saveToQueueFile(jsonString);
}

void saveToQueueFile(String jsonString) {
  int fileIndex = 1;
  char fileName[20];

  // Cari file kosong di SD card
  do {
    snprintf(fileName, sizeof(fileName), "/queue%d.txt", fileIndex++);
  } while (SD.exists(fileName));

  // Simpan JSON ke file baru
  writeFile(SD, fileName, jsonString.c_str());
  Serial.println("Saved to queue: " + String(fileName));
}

bool SendDataQueue() {
  bool result = false;

  if (xSemaphoreTake(sdCardMutex, portMAX_DELAY)) {
    do {
      File root = SD.open("/");
      if (!root || !root.isDirectory()) {
        Serial.println("Failed to open root directory or not a directory!");
        break;
      }

      File file = root.openNextFile();
      while (file) {
        String fileName = file.name();

        if (fileName.startsWith("queue") && fileName.endsWith(".txt")) {

          String payload;
          readFileContent(file, payload);
          Serial.println("📦 Payload:");
          Serial.println(payload);

          if (payload.length() > 0) {
            WiFiClientSecure client;
            client.setInsecure();  // bypass SSL (untuk testing/dev)

            if (http.begin(client, serverUrl)) {
              http.setTimeout(4000);
              http.addHeader("Content-Type", "application/json");

              int httpResponseCode = http.POST(payload);
              Serial.println("📡 Server Response: " + String(httpResponseCode));

              if (httpResponseCode == 200 || httpResponseCode == 201 ) {
                Serial.println("✅ Success! Deleting file: " + fileName);
                lcd.setCursor(18, 0);
                lcd.print(" ");
                deleteFile(SD, ("/" + fileName).c_str());
                http.end();
                file.close();
                result = true;
                break;
              } else {
                Serial.println("❌ Failed to send, will retry later.");
                lcd.setCursor(18, 0);
                lcd.print("!");
                http.end();
                file.close();
                break;
              }
            }
            http.end();
            file.close();
            root.close();
            break;
            return true;  // kirim hanya 1 file per kali panggil
          } else {
            Serial.println("⚠️ Empty file, deleting: " + fileName);
            deleteFile(SD, ("/" + fileName).c_str());
            file.close();
            root.close();
            result = true;
            break;
          }
        }

        file.close();
        file = root.openNextFile();
        vTaskDelay(1);
      }

      root.close();
    } while (false);  // biar bisa pakai 'break' buat early exit
    //    Serial.println("🔓 Kunci akses SD Card dikembalikan.");
    xSemaphoreGive(sdCardMutex);
  }
  return result;
}

void SendDataTask(void *pvParameters) {
  while (true) {
    if (WiFi.status() == WL_CONNECTED) {
      bool sent = SendDataQueue();  // Kirim 1 file per kali panggil
      if (!sent) {
        vTaskDelay(2000 / portTICK_PERIOD_MS);  // Tidak ada yang dikirim, delay lebih lama
      }
    }
    else {
      //Serial.println("🔌 WiFi not connected.");
      lcd.setCursor(19, 0);
      lcd.print("?");
      vTaskDelay(5000 / portTICK_PERIOD_MS);  // WiFi belum connect
    }
    vTaskDelay(5000 / portTICK_PERIOD_MS);
  }
}

void setup() {
  Serial.begin(115200);

  lcdSemaphore = xSemaphoreCreateMutex();

  lcd.init();
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("System Start....");

  pinMode(CONFIG_BUTTON, INPUT_PULLUP);
  preferences.begin("sijahit", false);
  storedUrl = preferences.getString("server_url", "").c_str();
  if (storedUrl.length() > 0) {
    serverUrl = storedUrl;
  }
  else {
    serverUrl = serverUrl;  // fallback default
  }
  loadTypes();                          // load nama karakter terbaru
  KunciBaru = preferences.getString("kunci", "");
  if (KunciBaru.length() > 0) {
    kunci = KunciBaru;
  }
  else {
    kunci = kunci;  // fallback default
  }
  
  Nama_MesinBaru = preferences.getString("Nama_Mesin", "");
  if (Nama_MesinBaru.length() > 0) {
    Nama_Mesin = Nama_MesinBaru;
  }
  else {
    Nama_Mesin = Nama_Mesin;  // fallback default
  }
  delay(2000);

  setupWiFi(); // menjalankan void untuk koneksi wifi

  pinMode(HALL_SENSOR_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(HALL_SENSOR_PIN), detectMagnet, RISING);
  pinMode(CLK, INPUT_PULLUP);
  pinMode(DT, INPUT_PULLUP);
  pinMode(SW, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(CLK), readEncoder, CHANGE);
  attachInterrupt(digitalPinToInterrupt(DT), readEncoder, CHANGE);
  pinMode(LED_M, OUTPUT);
  pinMode(LED_H, OUTPUT);
  digitalWrite (LED_M, LOW);
  digitalWrite (LED_H, HIGH);

  for (int i = 0; i < 10; i++) {
    pinMode(buttonPins[i], INPUT_PULLUP);
  }
  pinMode(SAVE_BUTTON, INPUT_PULLUP);  // tombol ke GND

  sdCardMutex = xSemaphoreCreateMutex();
  Task_SyncTime(); // membuat file dan nama file ke SD card
  EEPROM.begin(512);  // Hanya dipanggil sekali
  readFromEEPROM();   // Baca data dari EEPROM

  lastPosition = selectedIndex;
  a = selection[selectedIndex][0];  // Terapkan nilai rotary terakhir

  if (selectedButton < 0 || selectedButton >= 10) {
    selectedButton = 0; // Default ke Pet jika data tidak valid
  }
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Server : ");
  lcd.setCursor(0, 1);
  lcd.print(serverUrl);
  delay(5000);
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("System Ready...");
  Serial.println("System Ready");
  delay(2000);

  lcd.clear();
  lcd.setCursor(0, 2);
  lcd.print("Type: ");
  lcd.setCursor(0, 3);
  lcd.print("Kerapatan:");

  // Buat task dengan FreeRTOS
  xTaskCreatePinnedToCore(Task_Sensor, "SensorTask", 4096, NULL, 4, &TaskSensor, 1);
  xTaskCreatePinnedToCore(Task_Stopwatch, "StopwatchTask", 4096, NULL, 5, &TaskStopwatch, 1);
  xTaskCreatePinnedToCore(Task_Display, "DisplayTask", 4096, NULL, 4, &TaskDisplay, 1);
  xTaskCreatePinnedToCore(Task_Rotary, "RotaryTask", 4096, NULL, 3, &TaskRotary, 1);
  xTaskCreatePinnedToCore(Task_AutoSave, "AutoSaveTask", 4096, NULL, 3, &TaskAutoSave, 1);
  xTaskCreatePinnedToCore(Task_DownTime, "DownTimeTask", 4096, NULL, 5, &TaskDownTime, 0);
  xTaskCreatePinnedToCore(SendDataTask, "TaskSendData", 8192, NULL, 1, &TaskSendData, 0);
}

void loop() {
  // Kosong karena semua berjalan di FreeRTOS
}
