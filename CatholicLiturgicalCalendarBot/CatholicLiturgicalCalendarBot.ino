#include <WiFi.h>
#include <WiFiManager.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <time.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

const char* setupAPName = "LitCalDevice-setup";

const char* apiURL =
  "https://litcal.johnromanodorazio.com/api/v5/calendar?locale=it&year_type=CIVIL";


// Fires when WiFiManager opens its config portal; tell the user on the OLED
// how to join the setup AP so they can enter their WiFi credentials.
void onConfigPortalStart(WiFiManager *wm) {
  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("WiFi setup needed");
  display.println("");
  display.println("Join AP:");
  display.println(setupAPName);
  display.println("");
  display.println("then open browser");
  display.display();
}


// Decode \uXXXX → UTF‑8 (Italian accents) (still figuring this out)
String decodeUnicode(String s) {
  String out = "";
  for (int i = 0; i < s.length(); i++) {
    if (s[i] == '\\' && i + 5 < s.length() && s[i+1] == 'u') {
      String hex = s.substring(i+2, i+6);
      char unicodeChar = (char) strtol(hex.c_str(), NULL, 16);
      out += unicodeChar;
      i += 5;
    } else {
      out += s[i];
    }
  }
  return out;
}


//OLED cannot display accented characters → normalize to ASCII
String normalizeOLED(String s) {
  s.replace("à", "a");
  s.replace("è", "e");
  s.replace("é", "e");
  s.replace("ì", "i");
  s.replace("ò", "o");
  s.replace("ù", "u");
  return s;
}


//Get today's date in LitCal format: YYYY-MM-DDT00:00:00+00:00
String getTodayLitcalFormat() {
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");

  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    return "";
  }

  char dateStr[40];
  strftime(dateStr, sizeof(dateStr), "%Y-%m-%dT00:00:00+00:00", &timeinfo);

  return String(dateStr);
}


void setup() {
  Serial.begin(115200);

  // OLED INIT
  Wire.begin(21, 22);
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(0, 0);
  display.println("Connecting WiFi...");
  display.display();

  WiFiManager wm;
  wm.setAPCallback(onConfigPortalStart);
  wm.setConfigPortalTimeout(180);

  if (!wm.autoConnect(setupAPName)) {
    display.clearDisplay();
    display.setCursor(0, 0);
    display.println("WiFi setup failed");
    display.println("Power-cycle to retry");
    display.display();
    return;
  }

  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("WiFi connected");
  display.display();
  delay(500);

  fetchAndDisplayFeast();
}

void loop() {}



void fetchAndDisplayFeast() {
  //Get today's liturgical date
  String targetDate = getTodayLitcalFormat();
  String targetKey = "\"date\":\"" + targetDate + "\"";

  Serial.print("Looking for: ");
  Serial.println(targetKey);

  HTTPClient http;
  http.begin(apiURL);
  http.addHeader("Accept-Encoding", "identity");
  http.useHTTP10(true);

  int code = http.GET();
  if (code != 200) {
    Serial.print("HTTP error: ");
    Serial.println(code);
    return;
  }

  WiFiClient* stream = http.getStreamPtr();

  Serial.println("Streaming JSON...");

  String buffer = "";
  bool found = false;
  String captured = "";

  while (stream->connected() || stream->available()) {
    int c = stream->read();
    if (c < 0) continue;

    char ch = (char)c;
    buffer += ch;

    //Detect the date
    if (!found && buffer.indexOf(targetKey) != -1) {
      found = true;
      Serial.println("MATCH FOUND — capturing object...");

      // Find start of object
      int start = buffer.lastIndexOf('{');
      if (start >= 0) {
        captured = buffer.substring(start);
      }
    }
    else if (found) {
      captured += ch;

      // End of object
      if (ch == '}') break;
    }

    // Keep buffer small
    if (buffer.length() > 500) buffer.remove(0, 250);
  }

  http.end();

  Serial.println("Captured:");
  Serial.println(captured);


  //Extract "name":"..."
  String feastName = "Nessun evento";

  int namePos = captured.indexOf("\"name\":\"");
  if (namePos >= 0) {
    namePos += 8; // skip "name":" 
    int endPos = captured.indexOf("\"", namePos);
    if (endPos > namePos) {
      feastName = captured.substring(namePos, endPos);
      feastName = decodeUnicode(feastName);
      feastName = normalizeOLED(feastName);
    }
  }

  Serial.println("Feast name:");
  Serial.println(feastName);


  //OLED OUTPUT
  display.clearDisplay();
  display.setCursor(0, 0);
  display.println(targetDate);
  display.println("");
  display.println(feastName);
  display.display();
}
