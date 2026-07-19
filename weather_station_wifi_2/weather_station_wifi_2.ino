// Visual Micro is in vMicro>General>Tutorial Mode
// 
/*
    Name:       weather_station_wifi_2.ino
    Created:	5/6/2024 8:38:09 μμ
    Author:     ROUSIS_FACTORY\user
*/
// Visual Micro is in vMicro>General>Tutorial Mode
// 
/*
    Name:       weather_station_wifi.ino
    Created:	11/4/2024 3:58:38 μμ
    Author:     ROUSIS_FACTORY\user
*/

#include <esp32fota.h>
#include <WiFi.h>
#include <DNSServer.h>
#include <ESPUI.h>
#include <EEPROM.h>
#include "time.h"
//#include <TH06_dev.h>
#include <DFRobot_SHT3x.h>
#include "Arduino.h"
#include "Wire.h"
#include "THSensor_base.h"
#include "DFRobot_ICP10111.h"
#include <limits.h>
#include <Adafruit_NeoPixel.h>
//Set whatch dog timer
#include "esp_task_wdt.h"
#define WDT_TIMEOUT 10
#define uS_TO_S_FACTOR 1000000UL   /* Conversion factor for micro seconds to seconds */

#define TIME_TO_SLEEP  240 //300 //3600        /* Time ESP32 will go to sleep (in seconds) 3600 seconds = 1 hour */
#define SOLAR_PANEL 1
#define WIND_SAMPLES 100
#define MEASUREMENT_TIME 50 //60 1 second

#define EEP_WIFI_SSID 0 // 32 bytes
#define EEP_WIFI_PASS 32 // 64 bytes
#define EEP_USER_LOGIN 128 // 32 bytes
#define EEP_USER_PASS 160 // 32 bytes
#define EEP_DEFAULT_LOGIN 192 // 1 byte

#define OPEN_HOT_SPOT 20    //19

#define I2C_SDA              21
#define I2C_SCL              22


#define VOLTAGE_PIN 14
// Μέγιστη τιμή που μπορεί να διαβάσει ο ADC (συνήθως 4095 για 12-bit)
const int ADC_MAX = 2100; // 4095;
// Αναφορά τάσης του ESP32 (συνήθως 3.3V)
const float V_REF = 4.2F;
// Λόγος διαιρέτη τάσης (470KΩ + 470KΩ)
const float voltageDividerRatio = 4.2;

const String soft_version = "2.0.3";
const String station_name = "Vourvourou";
const char* soft_ID = "Rousis Systems LTD\nWiFi_Weatherstation_2";
const char* ssid = "rousis_hs";
const byte DNS_PORT = 53;
IPAddress apIP(192, 168, 4, 1);
DNSServer dnsServer;
// esp32fota esp32fota("<Type of Firme for this device>", <this version>, <validate signature>);
esp32FOTA esp32FOTA("esp32-fota-http", soft_version, false);
const char* manifest_url = "http://smart-q.eu/fota/weather_station_wifi_2.json";
//--------------------------------------------------------------------------------
const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = 0;
const int   daylightOffset_sec = 3600;
//-----------------------------------------------------------------------------------------------
#define REPORT_PERIOD 1000
volatile unsigned int rotation_took0;
volatile unsigned int rotation_took1;
volatile signed int direction_latency0;
volatile signed int direction_latency1;
volatile unsigned long last_rotation_at = millis();
unsigned long last_upload = 0;
bool blink = false;
String stored_user, stored_password;
String stored_ssid, stored_pass;

float avg_wind = 0;
float max_wind = 0;
float min_wind = 0;
float dir_wind = NAN;
int wind_index = 0;
int samples_number = 0;
uint8_t errors = 0;
int dir_index = 0;
float last_wind = 0;
float wind_records[WIND_SAMPLES];
float wdir_records[WIND_SAMPLES];

String log_wind; // for debugging
String log_wdir; // for debugging

unsigned long last_report = millis();

// Which pin on the Arduino is connected to the NeoPixels?
#define PIN        48 
Adafruit_NeoPixel pixels(1, PIN, NEO_GRB + NEO_KHZ800);

typedef struct
{
    unsigned long epochTime;
    String datetime;
    String version;
    String signal;
    String station;
    float temp;
    float intemp;
    float humi;
    float wind;
    float maxwind;
	float minwind;
    float wdir;
    float rain;
    float pres;
    float alti;
    float bat;
    int samples;

} record_type;
String STime;
//TH06_dev TH06;
DFRobot_SHT3x   sht3x;
//-----------------------------------------------------------------------------------------------
DFRobot_ICP10111 icp;
//-----------------------------------------------------------------------------------------------
// GUI settings
uint16_t percent_select, duration_select;

uint16_t password_text, user_text;
uint16_t wifi_ssid_text, wifi_pass_text;

uint16_t status;
uint16_t soft_status;
uint16_t WiFiStatus;

void enterWifiDetailsCallback(Control* sender, int type) {
    if (type == B_UP) {
        if (sender->label == "WiFi")
        {
            Serial.println();
            Serial.print("Saving credentials to EPROM: ");
            Serial.print(ESPUI.getControl(wifi_ssid_text)->value);
            Serial.print(" - Size: ");
            Serial.println(sizeof(ESPUI.getControl(wifi_ssid_text)->value));
            /* Serial.println(ESPUI.getControl(wifi_pass_text)->value); */
            writeString(EEP_WIFI_SSID, ESPUI.getControl(wifi_ssid_text)->value, 32);
            writeString(EEP_WIFI_PASS, ESPUI.getControl(wifi_pass_text)->value, 64);
            //EEPROM.commit();

            ESPUI.getControl(status)->value = "Saved credentials to EEPROM<br>SSID: "
                + read_String(EEP_WIFI_SSID, 32)
                + "<br>Password: " + read_String(EEP_WIFI_PASS, 32);
            ESPUI.updateControl(status);

            Serial.println(read_String(EEP_WIFI_SSID, 32));
            Serial.println(read_String(EEP_WIFI_PASS, 32));
        }
        else if (sender->label == "User") {
            Serial.println();
            Serial.println("Saving User to EPROM: ");
            /*Serial.println(ESPUI.getControl(user_text)->value);
            Serial.println(ESPUI.getControl(password_text)->value);*/
            writeString(EEP_USER_LOGIN, ESPUI.getControl(user_text)->value, sizeof(ESPUI.getControl(user_text)->value));
            writeString(EEP_USER_PASS, ESPUI.getControl(password_text)->value, sizeof(ESPUI.getControl(password_text)->value));
            //EEPROM.commit();

            ESPUI.getControl(status)->value = "Saved login details to EEPROM<br>User name: "
                + read_String(EEP_USER_LOGIN, 32)
                + "<br>Password: " + read_String(EEP_USER_PASS, 32);
            ESPUI.updateControl(status);
            Serial.println(read_String(EEP_USER_LOGIN, 32));
            Serial.println(read_String(EEP_USER_PASS, 32));
        }


        /*Serial.println("Reset..");
        ESP.restart();*/
    }
}

void ResetCallback(Control* sender, int type) {
    if (type == B_UP) {
        Serial.println("Reset..");
        ESP.restart();
    }
}

void textCallback(Control* sender, int type) {
    //This callback is needed to handle the changed values, even though it doesn't do anything itself.
}
// ----------------- EEPROM functions -----------------
void writeString(char add, String data, uint8_t length)
{
    int _size = length; // data.length();
    int i;
    for (i = 0; i < _size; i++)
    {
        if (data[i] == 0) { break; }
        EEPROM.write(add + i, data[i]);
    }
    EEPROM.write(add + i, '\0');   //Add termination null character for String Data
    EEPROM.commit();
}

String read_String(char add, uint8_t length)
{
    int i;
    char data[100]; //Max 100 Bytes
    int len = 0;
    unsigned char k;
    k = EEPROM.read(add);
    while (k != '\0' && len < length)   //Read until null character
    {
        k = EEPROM.read(add + len);
        data[len] = k;
        len++;
    }
    data[len] = '\0';
    return String(data);
}
// ----------------- WiFi and User credentials -----------------
void ReadWiFiCrententials() {
    //uint8_t DefaultWiFi = EEPROM.read(EEP_DEFAULT_WiFi);
    if (EEPROM.read(EEP_DEFAULT_LOGIN)) { ///testing to default  || digitalRead(OPEN_HOT_SPOT) == 0
        Serial.println("Load default WiFi Crententials..");
        //unsigned int i;
        stored_ssid = "Rousis"; //"Zyxel_816E51" "rousis"
        stored_pass = "rousis074520198"; // "8GJ4B3GP" "rousis074520198"
        writeString(EEP_WIFI_SSID, stored_ssid, sizeof(stored_ssid));
        writeString(EEP_WIFI_PASS, stored_pass, sizeof(stored_pass));
        stored_user = "espboard";
        stored_password = "12345678";
        writeString(EEP_USER_LOGIN, stored_user, sizeof(stored_user));
        writeString(EEP_USER_PASS, stored_password, sizeof(stored_password));

        EEPROM.write(EEP_DEFAULT_LOGIN, 0);
        EEPROM.commit();
    }
    else {
        stored_ssid = read_String(EEP_WIFI_SSID, 32);
        stored_pass = read_String(EEP_WIFI_PASS, 32);
    }
}

void Readuserdetails(void) {
    stored_user = read_String(EEP_USER_LOGIN, 32);
    stored_password = read_String(EEP_USER_PASS, 32);

    Serial.println();
    Serial.print("stored_user: ");
    Serial.println(stored_user);
    Serial.print("stored_password: ");
    Serial.println(stored_password);
    /*readStringFromEEPROM(stored_user, 128, 32);
    readStringFromEEPROM(stored_password, 160, 32);*/
}

// ----------------- WiFi credentials -----------------
// make connection to the server https://smart-q.eu/weatherstation/wifiw.php
// and send the data to the server in the form of an http POST request
void send_data_to_server(record_type record)
{
    WiFiClient client;
    const int httpPort = 80;
    if (!client.connect("smart-q.eu", httpPort)) {
        Serial.println("connection failed");
        pixels.setPixelColor(0, pixels.Color(200, 0, 0));
        pixels.show();
        //reset the device
        ESP.restart();
        return;
    }

    String httpRequestData = "epoch=" + String(record.epochTime) + "&" +
        "datetime=" + String(record.datetime) + "&" +
        "temp=" + String(record.temp) + "&" +
        "intemp=" + String(record.intemp) + "&" +
        "humi=" + String(record.humi) + "&" +
        "wind=" + String(record.wind) + "&" +
        "maxwind=" + String(record.maxwind) + "&" +
        "minwind=" + String(record.minwind) + "&" +
        "wdir=" + String(record.wdir) + "&" +
        "rain=" + String(record.rain) + "&" +
        "pres=" + String(record.pres) + "&" +
        "alti=" + String(record.alti) + "&" +
        "batt=" + String(record.bat) + "&" +
        "version=" + String(record.version) + "&" +
        "station=" + String(record.station) + "&" +
        "log_wind=" + log_wind + "&" +
        "log_wdir=" + log_wdir + "&" +
        "local_IP=" + WiFi.localIP().toString() + "&" +
        "samples=" + String(record.samples) + "&" +
        "signal=" + String(record.signal) + "\r\n\r\n";

    // We now create a URI for the request
    String url = "/weatherstation/wifiw2.php";
    String server = "smart-q.eu";
    Serial.print("Requesting URL: ");
    Serial.println(url);
    // This will send the request to the server

    client.print(String("POST ") + url + " HTTP/1.1\r\n");
    client.print(String("Host: ") + server + "\r\n");
    client.println("Connection: close");
    client.println("Content-Type: application/x-www-form-urlencoded");
    client.print("Content-Length: ");
    client.println(httpRequestData.length());
    client.println();
    client.println(httpRequestData);

    unsigned long timeout = millis();
    while (client.connected() && millis() - timeout < 10000L) {
        // Read all the lines of the reply from server and print them to Serial
        while (client.available()) {
            String line = client.readStringUntil('\r');
            Serial.print(line);
        }
    }
    Serial.println();
    Serial.println("closing connection");

    pixels.setPixelColor(0, pixels.Color(0, 0, 200));
    pixels.show();
}


//-----------------------------------------------------------------------------------------------
void setup() {
    EEPROM.begin(255);
    Serial.begin(115200);        // start serial for output
    while (!Serial) {
        delay(10); // wait for serial port to connect. Needed for native USB port only
	}

    pinMode(OPEN_HOT_SPOT, INPUT_PULLUP);
	delay(100);

    //Set the watchdog timer
    esp_task_wdt_init(WDT_TIMEOUT, true); //enable panic so ESP32 restarts
    esp_task_wdt_add(NULL); //add current thread to WDT watch

    //set the resolution to 10 bits
	analogReadResolution(10);

    pinMode(15, INPUT);
    pinMode(16, INPUT);

    
    attachInterrupt(15, isr_rotated, RISING); // pin18 is int0.
    attachInterrupt(16, isr_direction, RISING); // pin19 is int1.

    rotation_took0 = 0;
    rotation_took1 = 0;
    direction_latency0 = 0;
    direction_latency1 = 0;

    Serial.println();
    /* Reset HP20x_dev */
    //TH06.begin();
    // 
    
    // Εκκίνηση ICP-10111
    if (!icp.begin()) {
        Serial.println("Failed to initialize ICP10111!");
    }
    else {
        Serial.println("ICP10111 initialized.");
    }
    icp.setWorkPattern(icp.eNormal); 

    //Wire.begin(I2C_SDA, I2C_SCL, 50000);
    Serial.println("I2C initialized at 50kHz");
    if (sht3x.begin() != 0) {
        Serial.println("Failed to Initialize the chip, please confirm the wire connection");
    }
    else
    {
        Serial.println("SHT3x initialized.");
    }

    
    //-----------------------------------------------------------------------------------------------
    esp32FOTA.setManifestURL(manifest_url);
    esp32FOTA.printConfig();
    //-----------------------------------------------------------------------------------------------
    // Connect to Wi-Fi network with SSID and password
    ReadWiFiCrententials();

    // Print the OPEN_HOT_SPOT pin state
    Serial.println();
    Serial.print("OPEN_HOT_SPOT pin state: ");
    Serial.println(digitalRead(OPEN_HOT_SPOT) == LOW ? "LOW" : "HIGH");

    // Check if OPEN_HOT_SPOT button is pressed at startup (LOW = pressed due to INPUT_PULLUP)
    if (digitalRead(OPEN_HOT_SPOT) == LOW) {
        // Button pressed at startup -> Create hotspot directly, skip WiFi connection
        Serial.print("\n\nOPEN_HOT_SPOT LOW at startup - Creating hotspot directly");

        WiFi.mode(WIFI_AP);
        WiFi.softAPConfig(apIP, apIP, IPAddress(255, 255, 255, 0));
        WiFi.softAP(ssid);

        uint8_t timeout = 5;
        do {
            delay(500);
            Serial.print(".");
            timeout--;
        } while (timeout);

        Serial.println("\nHotspot mode active. Access point ready.");
        Serial.println("Connect to: ");
        Serial.println(ssid);
        Serial.print("IP address: ");
        Serial.println(WiFi.softAPIP());
    }
    else {
        // Normal operation - try to connect to WiFi
        WiFi.mode(WIFI_MODE_STA);
        WiFi.begin(stored_ssid.c_str(), stored_pass.c_str());
        Serial.print("\n\nTry to connect to existing network");

        esp_task_wdt_reset();
        uint8_t timeout = 10;

        // Wait for connection, 5s timeout
        do {
            delay(500);
            Serial.print(".");
            timeout--;
        } while (timeout && WiFi.status() != WL_CONNECTED);

        esp_task_wdt_reset();

        // Check if WiFi connection failed
        if (WiFi.status() != WL_CONNECTED) {
            // WiFi failed -> Go to sleep and retry later
            Serial.println("\n\nWiFi connection failed. Going to deep sleep...");
            pixels.setPixelColor(0, pixels.Color(200, 0, 0)); // Red = sleep due to WiFi failure
            pixels.show();
            delay(100);
            Serial.flush();
            esp_sleep_enable_timer_wakeup(TIME_TO_SLEEP * uS_TO_S_FACTOR);
            esp_deep_sleep_start();
        }
    }

    esp_task_wdt_reset();

    Serial.println("");
    Serial.println("WiFi Initialise finished");
    Serial.println("IP address: ");
    Serial.println(WiFi.localIP());

    //-----------------------------------------------------------------------------------------------
    // AUTOMATIC FOTA CHECK - Check once at boot, disable WDT during update
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("Checking for firmware updates...");

        // Disable watchdog during FOTA check and update
        esp_task_wdt_delete(NULL);

        bool updateNeeded = esp32FOTA.execHTTPcheck();
        if (updateNeeded) {
            Serial.println("Firmware update available! Updating...");
            pixels.setPixelColor(0, pixels.Color(200, 100, 0)); // Orange during update
            pixels.show();
            esp32FOTA.execOTA(); // This will reboot if successful
        }
        else {
            Serial.println("Firmware is up to date.");
        }

        // Re-enable watchdog after FOTA check
        esp_task_wdt_add(NULL);
        esp_task_wdt_reset();
    }
    //-----------------------------------------------------------------------------------------------

    Serial.println("");
    Serial.println("WiFi Initialise finished");
    Serial.println("IP address: ");
    Serial.println(WiFi.localIP());
    //-----------------------------------------------------------------------------------------------
    // Initialize a NTPClient to get time
    // Init and get the time
    configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
    printLocalTime();
    //-----------------------------------------------------------------------------------------------
    //------------------------------------------------------------------------

    dnsServer.start(DNS_PORT, "*", apIP);

    Serial.println("\n\nWiFi parameters:");
    Serial.print("Mode: ");
    Serial.println(WiFi.getMode() == WIFI_AP ? "Station" : "Client");
    Serial.print("IP address: ");
    Serial.println(WiFi.getMode() == WIFI_AP ? WiFi.softAPIP() : WiFi.localIP());

    Serial.println("WiFi mode:");
    Serial.println(WiFi.getMode());
    //---------------------------------------------------------------------------------------------
    //We need this CSS style rule, which will remove the label's background and ensure that it takes up the entire width of the panel
    String clearLabelStyle = "background-color: unset; width: 100%;";

    uint16_t tab1 = ESPUI.addControl(ControlType::Tab, "Main Display", "Main Display");
    uint16_t tab2 = ESPUI.addControl(ControlType::Tab, "User Settings", "User");
    uint16_t tab3 = ESPUI.addControl(ControlType::Tab, "WiFi Settings", "WiFi");

    Readuserdetails();
    user_text = ESPUI.addControl(Text, "User name", stored_user, Alizarin, tab2, textCallback); // stored_user
    ESPUI.addControl(Max, "", "32", None, user_text);
    password_text = ESPUI.addControl(Text, "Password", stored_password, Alizarin, tab2, textCallback); //stored_password
    ESPUI.addControl(Max, "", "32", None, password_text);
    ESPUI.setInputType(password_text, "password");
    ESPUI.addControl(Button, "User", "Save", Peterriver, tab2, enterWifiDetailsCallback);

    wifi_ssid_text = ESPUI.addControl(Text, "SSID", stored_ssid, Alizarin, tab3, textCallback); // stored_ssid
    ESPUI.addControl(Max, "", "32", None, wifi_ssid_text);
    wifi_pass_text = ESPUI.addControl(Text, "Password", stored_pass, Alizarin, tab3, textCallback); //stored_pass
    ESPUI.addControl(Max, "", "64", None, wifi_pass_text);
    ESPUI.addControl(Button, "WiFi", "Save", Peterriver, tab3, enterWifiDetailsCallback);

    ESPUI.addControl(ControlType::Button, "Reset device", "Reset", ControlColor::Emerald, tab3, &ResetCallback);

    //WiFiStatus = ESPUI.addControl(Label, "WiFi Status", "Wifi Status ok", ControlColor::None, tab3);
    soft_status = ESPUI.addControl(Label, "Soft Status", "version:", Wetasphalt, tab1);
    ESPUI.getControl(soft_status)->value = "Version: " + soft_version;
    ESPUI.updateControl(soft_status);

    status = ESPUI.addControl(Label, "Status", "System status: OK", Wetasphalt, Control::noParent);
    ESPUI.getControl(status)->value = "Status: = ";

    ESPUI.addControl(Separator, soft_ID, "", Peterriver, tab1);

    ESPUI.begin("- Accces Control", stored_user.c_str(), stored_password.c_str()); //"espboard", 

    //Status update
    ESPUI.getControl(status)->value = "Station status: ";
    ESPUI.updateControl(status);
    //-----------------------------------------------------------------------------------------------
    // Set the hostname
    pixels.setPixelColor(0, pixels.Color(200, 200, 200));
    pixels.show();
    interrupts();

    // If is in hot spot mode loop forever and handle DNS requests
    if (WiFi.getMode() == WIFI_AP) {
        Serial.println("Hotspot mode active. Waiting for clients to connect...");
        while (true) {
            esp_task_wdt_reset();  // Reset watchdog timer
            dnsServer.processNextRequest();
            delay(10);
        }
    }

    // Configure the wake up source as timer wake up  
    esp_sleep_enable_timer_wakeup(TIME_TO_SLEEP * uS_TO_S_FACTOR);
}


void loop() {
    esp_task_wdt_reset();
    dnsServer.processNextRequest();
    // REMOVED: esp32FOTA.handle();
    // Check for a new version of the firmware

    /*Serial.println();
    Serial.println("======== start print ========");*/
    /*printLocalTime();*/
//-----------------------------------------------------------------------------------------------
    // read TH06 the sensor data
    /*float temper = TH06.ReadTemperature();
    Serial.print("Temperature: ");
    Serial.print(temper);
    Serial.println("C");*/
    //Serial.print("%\t");

    /*float humidity = TH06.ReadHumidity();
    Serial.print("Humidity: ");
    Serial.print(humidity);
    Serial.println("%");*/
    //-----------------------------------------------------------------------------------------------
    //// read BMP280 the sensor data
    //float   temp = bmp.getTemperature();
    //uint32_t    press = bmp.getPressure();
    //float   alti = bmp.calAltitude(SEA_LEVEL_PRESSURE, press);

    /*Serial.print("Internal temperature (unit Cels: "); Serial.println(temp);
    Serial.print("pressure (unit pa):         "); Serial.println(press);
    Serial.print("altitude (unit meter):      "); Serial.println(alti);*/
    //-----------------------------------------------------------------------------------------------
    // Read the wind speed and direction
    // The interrupts will update the global counters. Report what we know.
    unsigned long t0 = millis();

    noInterrupts();
    // print_debug();
    float wspeed = wspeed_to_real();
    float awa = wdir_to_degrees();
    interrupts();
    if (!isnan(wspeed))
    {
        //calculate  avg_wind * 150 % and if the wspeed is higher than this value then ignore the value

        wind_records[wind_index++] = wspeed;

    }
    else {
        wind_records[wind_index++] = 0;
    }

    if (!isnan(awa) && awa != 360.00)
    {
        wdir_records[dir_index++] = awa;
    }

    if (wind_index >= WIND_SAMPLES) wind_index = 0;

    /* Serial.print("wind:"); Serial.print(wspeed); Serial.println(" kts;");
     Serial.print("Direction:"); Serial.print(awa); Serial.println("");
     Serial.println("=========================");*/
     //-----------------------------------------------------------------------------------------------


    delay(REPORT_PERIOD - (millis() - t0));
    if (blink && WiFi.status() == WL_CONNECTED)
    {
        pixels.setPixelColor(0, pixels.Color(0, 0, 200));
        pixels.show();
        blink = false;
    }
    else if (blink && WiFi.status() != WL_CONNECTED)
    {
        pixels.setPixelColor(0, pixels.Color(200, 0, 100));
        pixels.show();
        blink = false;
    }
    else
    {
        pixels.setPixelColor(0, pixels.Color(0, 0, 0));
        pixels.show();
        blink = true;
    }

    //-----------------------------------------------------------------------------------------------
    // che the current epoch time and if passed 1 minute since last_upload call the function printLocalTime
    if (get_epoch_time() - last_upload > MEASUREMENT_TIME) {
        // If not connecter to the WiFi try to reconnect
        if (WiFi.status() != WL_CONNECTED) reconnect();

        pixels.setPixelColor(0, pixels.Color(200, 200, 0));                 
        pixels.show();
        calculate_wind();
        float temper = sht3x.getTemperatureC();
        float humidity = sht3x.getHumidityRH();
        printLocalTime();
        
        //ICP10111 measures
        float temp_in = icp.getTemperature();
        float alti = icp.getElevation();
        float press = (float)icp.getAirPressure() / 100;
		//for every 8.5 m of altitude the pressure increases by 1 hPa
		//press = press + (alti / 8.5);
		Serial.print("Internal temperature: ");
		Serial.println(temp_in); //temperature in Celsius
		Serial.print("Altitude: "); 
		Serial.println(alti); //altitude in meters
		Serial.print("Pressure: ");
		Serial.println(press); //pressure in hPa

        //get wifi signal
        int32_t rssi = WiFi.RSSI();
		//Convert the signal to human level 
		String signal = "";
		if (rssi <= -100) signal = "No signal";
		else if (rssi <= -90) signal = "Very weak";
		else if (rssi <= -80) signal = "Weak";
		else if (rssi <= -70) signal = "Good";
		else if (rssi <= -67) signal = "Very good";
		else signal = "Excellent";
		Serial.print("Signal strength: ");
		Serial.println(signal);

        Serial.print("Signal strength (RSSI): ");
        Serial.print(rssi);
        Serial.println(" dBm");

		//get the battery voltage
        // Ανάγνωση της αναλογικής τιμής από το pin
        int analogValue = analogRead(VOLTAGE_PIN);
		//print the analog value
		Serial.print("Analog value: ");
		Serial.println(analogValue);
        // Μετατροπή της αναλογικής τιμής σε τάση
        float measuredVoltage = (analogValue / float(ADC_MAX)) * V_REF;
        // Αναστροφή της επίδρασης του διαιρέτη τάσης
        float voltage = measuredVoltage * voltageDividerRatio;
        Serial.print("Battery voltage: ");
        Serial.println(voltage);

        // send the data to the server
        Serial.println("Sending data to server");
        record_type record;
        record.epochTime = get_epoch_time();
        struct tm timeinfo;
        getLocalTime(&timeinfo);
        char timehelp[20] = { 0 };
        strftime(timehelp, 20, "%Y-%m-%d %H:%M:%S", &timeinfo);
        record.datetime = String(timehelp);
        record.temp = temper;
        record.intemp = temp_in;
        record.humi = humidity;
        record.wind = avg_wind;
        record.maxwind = max_wind;
		record.minwind = min_wind;
        record.wdir = dir_wind;
        record.rain = 0;
        record.pres = press;
        record.alti = alti;
        record.bat = voltage;
        record.version = soft_version;
        record.signal = signal;
        record.station = station_name;
        record.samples = samples_number;
        send_data_to_server(record);        


        if (WiFi.getMode() != WIFI_AP && last_upload)  //if (SOLAR_PANEL && last_upload)
        {
            delay(100);
            Serial.println("Going to sleep first try");
            Serial.flush();
            esp_sleep_enable_timer_wakeup(TIME_TO_SLEEP * uS_TO_S_FACTOR);
            esp_deep_sleep_start();
            Serial.println("Going to sleep first try");
            delay(1000);
            Serial.flush();
            esp_sleep_enable_timer_wakeup(TIME_TO_SLEEP * uS_TO_S_FACTOR);
            esp_deep_sleep_start();
            Serial.println("Imposimble to sleep...");
        }

		Serial.println();
		Serial.println("Din't sleep, continue working...");
		Serial.println("Is in Hotspot mode? " + String(WiFi.getMode() == WIFI_AP ? "Yes" : "No"));
        last_upload = get_epoch_time();
    }
}


//-----------------------------------------------------------------------------------------------
// If not connecter to the WiFi try to reconnect
void reconnect() {
    // Loop until we're reconnected
    if (WiFi.status() != WL_CONNECTED) {
        //Not connected to the WiFi, reset device
        pixels.setPixelColor(0, pixels.Color(200, 0, 0));
        pixels.show();

        Serial.println("Not connected to the WiFi, reset device");
        ESP.restart();

        //Serial.print("Attempting to connect to SSID: ");
        //Serial.println(stored_ssid);
        //// Connect to WPA/WPA2 network. Change this line if using open or WEP network:
        //WiFi.begin(stored_ssid.c_str(), stored_pass.c_str());
        //int i = 0;
        //while (WiFi.status() != WL_CONNECTED) {
        //	delay(500);
        //	Serial.print(".");
        //	i++;
        //	if (i > 20) {
        //		Serial.println("Cannot connect to WiFi");
        //		break;
        //	}
        //}
    }
    Serial.println("Connected to WiFi");
}


//--------------------------------------------------
//calculate the average and max wind speed and direction
void calculate_wind() {

    //uint8_t cnt = 0;
    //errors = 0;
    //// Check for max and clear the spike errors
    //while (check_max() == false)
    //{
    //    cnt++;
    //    if (cnt > 50)
    //    {
    //        //exit while
    //        break;
    //    }
    //}

    Serial.print("Calculating wind samples: "); Serial.println(wind_index);
	samples_number = wind_index;
    //print the wdir records
    log_wind = ""; log_wdir = "";
    for (int i = 0; i < wind_index; i++) {
        log_wind += String(wind_records[i]) + " ";
    }

    for (int i = 0; i < dir_index; i++) {
        log_wdir += String(wdir_records[i]) + " ";
    }

    log_wdir += " // errors: " + String(errors) + "  // wind_samples: " + String(wind_index);

    /*float sum_wind = 0;
    float sum_dir = 0;
    max_wind = 0;
    for (int i = 0; i < wind_index; i++) {
        sum_wind += wind_records[i];
        if (wind_records[i] > max_wind) max_wind = wind_records[i];
    }

    avg_wind = sum_wind / wind_index;
    wind_index = 0;*/

    filterWindData();

    dir_wind = calculateAverageWindDirection(wdir_records, dir_index);
    dir_index = 0;

    /*Serial.print("Average wind: "); Serial.print(avg_wind); Serial.println(" kts");
    Serial.print("Max wind: "); Serial.print(max_wind); Serial.println(" kts");
    Serial.print("Average direction: "); Serial.print(dir_wind); Serial.println("°");*/

    // Update the GUI status with the current time and the latest values
    // Sepparete the values with a break line
    struct tm timeinfo;
    getLocalTime(&timeinfo);
    char timehelp[20] = { 0 };
    strftime(timehelp, 20, "%Y-%m-%d %H:%M:%S", &timeinfo);

    ESPUI.getControl(status)->value = "Wind: " + String(avg_wind) + " kts<br>Max wind: " + String(max_wind)
        + " kts<br>Direction: " + String(dir_wind) + "°" + "<br>Time: " + String(timehelp);
    ESPUI.updateControl(status);


}

// Function to calculate the average wind direction
float calculateAverageWindDirection(float directions[], int numSamples) {
    float sumX = 0.0, sumY = 0.0;
    if (numSamples == 0)
        return NAN;
    // Convert each direction degree to its x and y components
    for (int i = 0; i < numSamples; ++i) {
        sumX += cos(directions[i] * M_PI / 180.0); // Convert degrees to radians
        sumY += sin(directions[i] * M_PI / 180.0);
    }

    // Calculate the average direction from the x and y components
    float avgDirectionRad = atan2(sumY, sumX);
    float avgDirectionDeg = avgDirectionRad * 180.0 / M_PI; // Convert radians to degrees
    if (avgDirectionDeg < 0)
        avgDirectionDeg += 360.0; // Normalize to [0, 360) degrees range

    return avgDirectionDeg;
}


// function to get the current epoch time
unsigned long get_epoch_time()
{
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo)) {
        Serial.println("Failed to obtain time");
        return 0;
    }
    return mktime(&timeinfo);
}

//-----------------------------------------------------------------------------------------------

bool valid_sensordata() {
    // XXX: wrapping timers?
    if (last_rotation_at + 10 * 1000 < millis()) return(false);
    else return(true);

    //-----------------------------------------------------------------------------------------------
    float wspeed = wspeed_to_real();
    float awa = wdir_to_degrees();

    Serial.print(wspeed);
    Serial.print(" Knts / ");
    Serial.print(awa);
    Serial.println("°");
}


float wspeed_to_real() {
    float mph = NAN;

    if (!valid_sensordata()) return(NAN);

    // avoid rewriting documented formulas.
    float r0 = 1.0 / (rotation_took0 / 1000.0);
    float r1 = 1.0 / (rotation_took1 / 1000.0);

    if (r0 < 0.010) mph = 0.0;
    else if (r0 < 3.229) mph = -0.1095 * r1 + 2.9318 * r0 - 0.1412;
    else if (r0 < 54.362) mph = 0.0052 * r1 + 2.1980 * r0 + 1.1091;
    else if (r0 < 66.332) mph = 0.1104 * r1 - 9.5685 * r0 + 329.87;

    if (isinf(mph) || isnan(mph) || mph < 0.0) return(NAN);

    float meters_per_second = mph * 0.48037;
    float knots = mph * 0.86897;

    return(knots);
}

float wdir_to_degrees() {
    float windangle;

    if (!valid_sensordata()) return(NAN);
    if (direction_latency0 < 0) return(NAN);

    float avg_rotation_time = ((float(rotation_took0) + float(rotation_took1)) / 2.0);
    // Serial.println(); Serial.print(avg_rotation_time);

    float phaseshift = float(direction_latency0) / avg_rotation_time;
    // Serial.print(" ms; "); Serial.print(phaseshift);

    if (isnan(phaseshift) || isinf(phaseshift)) windangle = NAN;
    else if (phaseshift == 0.0) windangle = 360.0;
    else if (phaseshift > 0.99) windangle = 360.0;
    else windangle = 360.0 * phaseshift;

    // Serial.print( " or "); Serial.print(awa); Serial.println(" degrees.");
    return(windangle);
}


/*
 * Interrupt called when the rotating part of the wind instrument
 * has completed one rotation.
 *
 * We can find the wind speed by calculating how long the complete
 * rotation took.
*/
void isr_rotated() {
    unsigned long now = millis();
    unsigned int last_rotation_took;

    // Handle wrapping counters.
    if (now < last_rotation_at)
        last_rotation_took = now + (ULONG_MAX - last_rotation_at);
    else
        last_rotation_took = now - last_rotation_at;

    // I'd love to log this somewhere, but no Serial inside an ISR.
    if (last_rotation_took < 0)
        last_rotation_took = 0;

    // spurious interrupt? ignore it.
    // (these are probably an artifact of the push button used for development)
    if (last_rotation_took < 2) return;

    last_rotation_at = now;

    rotation_took1 = rotation_took0;
    rotation_took0 = last_rotation_took;

    direction_latency1 = direction_latency0;
    direction_latency0 = -1;
}

/*
 * After the rotation interrupt happened, the rotating section continues
 * into the next round. Somewhere within that rotation we get a different
 * interrupt when a certain point of the wind wane/direction indicator is
 * passed. By counting how far into the rotation (assumed to be == last rotation)
 * we can compute the angle.
 *
*/
void isr_direction() {
    unsigned long now = millis();
    unsigned int direction_latency;

    if (now < last_rotation_at)
        direction_latency = now + (ULONG_MAX - last_rotation_at);
    else
        direction_latency = now - last_rotation_at;

    direction_latency0 = direction_latency;
}
//-----------------------------------------------------------------------------------------------
// Find the maximum value in the array
bool check_max() {
    if (wind_index < 6)
    {
        return true;
    }
    int i;

    if (wind_records[1] < (wind_records[0] * 0.8))
    {
        for (i = 0; i < wind_index; i++)
        {
            wind_records[i] = wind_records[i + 1];
        }
        wind_index--;
        errors++;
        return false;
    }
    else {
        max_wind = wind_records[0];
    }

    for (i = 1; i < wind_index; i++) {
        if (wind_records[i] > max_wind) {
            if (wind_records[i - 1] < (wind_records[i] * 0.8))
            {
                if (i == (wind_index - 1) || wind_records[i + 1] < (wind_records[i] * 0.8))
                {
                    while (i < wind_index)
                    {
                        wind_records[i] = wind_records[i + 1];
                        i++;
                    }
                    wind_index--;
                    errors++;
                    return false;
                }
                else {
                    max_wind = wind_records[i];
                }
            }
            else
            {
                max_wind = wind_records[i];
            }
        }
    }
    return true;
}
//-----------------------------------------------------------------------------------------------
void printLocalTime() {
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo)) {
        Serial.println("Failed to obtain time");
        return;
    }
    Serial.println(&timeinfo, "%A, %B %d %Y %H:%M:%S");
}

//IQR (Interquartile Range) 
void filterWindData() {
    float sorted[samples_number];
    memcpy(sorted, wind_records, samples_number * sizeof(float));

    // Ταξινόμηση δεδομένων
    sortArray(sorted, samples_number);

    // Εύρεση Q1, Q3 και IQR
    int mid = samples_number / 2;
    float Q1 = getMedian(sorted, mid);
    float Q3 = getMedian(sorted + mid + (samples_number % 2 == 0 ? 0 : 1), mid);
    float IQR = Q3 - Q1;

    float lowerBound = Q1 - 1.5 * IQR;
    float upperBound = Q3 + 1.5 * IQR;

    Serial.print("Q1: "); Serial.println(Q1);
    Serial.print("Q3: "); Serial.println(Q3);
    Serial.print("IQR: "); Serial.println(IQR);
    Serial.print("Lower Bound: "); Serial.println(lowerBound);
    Serial.print("Upper Bound: "); Serial.println(upperBound);

    // Δημιουργία νέου πίνακα με τις φιλτραρισμένες τιμές
    float filtered[samples_number];
    int count = 0;
    for (int i = 0; i < samples_number; i++) {
        if (wind_records[i] >= lowerBound && wind_records[i] <= upperBound) {
            filtered[count++] = wind_records[i];
        }
    }

    // Υπολογισμός μέσου όρου και μέγιστης τιμής από φιλτραρισμένα δεδομένα
    float sum = 0;
    max_wind = 0;
    for (int i = 0; i < count; i++) {
        sum += filtered[i];
        if (filtered[i] > max_wind) {
            max_wind = filtered[i];
        }
    }

    avg_wind = count > 0 ? sum / count : 0;
    min_wind = Q1;

    Serial.println();
    Serial.print("Filtered Count: "); Serial.println(count);
    Serial.print("Average Wind (Knots): "); Serial.println(avg_wind);
    Serial.print("Maximum Wind (Knots): "); Serial.println(max_wind);
    Serial.print("Minimum Wind (Filtered) in Knots: "); Serial.println(min_wind);
    Serial.println();
}

void sortArray(float arr[], int size) {
    for (int i = 0; i < size - 1; i++) {
        for (int j = i + 1; j < size; j++) {
            if (arr[i] > arr[j]) {
                float temp = arr[i];
                arr[i] = arr[j];
                arr[j] = temp;
            }
        }
    }
}

float getMedian(float arr[], int size) {
    if (size % 2 == 0)
        return (arr[size / 2 - 1] + arr[size / 2]) / 2.0;
    else
        return arr[size / 2];
}