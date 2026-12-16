#ifdef ICODESK_USE_SERVER
#include "LegacyServer.h"
#include "Display.h"
#include "modules.h"
#include "ApiUtils.h"
#include "RandomUtils.h"
#include "TextUtils.h"
#include <Preferences.h>
#include <WiFiManager.h>

namespace LegacyServer {
Preferences preferences;
String uuid;

// Server
const char* url = "http://192.168.188.24:3000";
StaticJsonDocument<512> config;
void drawInitializationScreen()
{
  tft.fillScreen(ST77XX_BLACK);
  String text = "Welcome to your new IcoDesk! To configure the device, please connect to the network \"IcoDeskWiFi\" and follow the instructions.";
  TextUtils::printLinesCentered(&tft, text, 10, 8, 10, 1, ST77XX_WHITE);
}

/* -------------------------------------------------------------------------- */
/*                                CONFIGURATION                               */
/* -------------------------------------------------------------------------- */

void getConfig()
{
  const char* configUrl = RandomUtils::concat(RandomUtils::concat(url, "/api/config/"), uuid.c_str());
  Serial.print("Fetching configuration from ");
  Serial.println(configUrl);

  try {
    ApiUtils::getJsonFromServer(&config, configUrl);
  }
  catch (const std::exception& e) {
    Serial.println(e.what());

    tft.fillScreen(ST77XX_BLACK);
    String text = "There was an error while fetching the configuration. Please check your internet connection and try again.";
    TextUtils::printLinesCentered(&tft, text, 10, 8, 10, 1, ST77XX_WHITE);
  }

  JsonObject colorsObject = config["colors"];

  colors[0] = RandomUtils::convertHexStringTo16BitColor(colorsObject["background"]);
  colors[1] = RandomUtils::convertHexStringTo16BitColor(colorsObject["foreground"]);
  colors[2] = RandomUtils::convertHexStringTo16BitColor(colorsObject["accent"]);
  colors[3] = RandomUtils::convertHexStringTo16BitColor(colorsObject["danger"]);

  const char* version = config["version"]; // "1.0.0"
  Serial.print("IcoDesk Version ");
  Serial.println(version);
}

IcoMod* createModuleInstance(JsonObject &moduleConfig)
{
  String moduleName = moduleConfig["name"];

  Serial.print("Create instance of ");
  Serial.print(moduleName);
  Serial.println(" module");

  JsonObject params = moduleConfig["config"];

  if (moduleName == "Logo")
  {
    return new IcoMod_Logo(&tft, colors, params);
  }
  if (moduleName == "Weather")
  {
    return new IcoMod_Weather(&tft, colors, params);
  }
  if (moduleName == "DateTime")
  {
    return new IcoMod_DateTime(&tft, colors, params);
  }

  return nullptr;
}

uint8_t begin(IcoMod* (&modules)[16])
{

  // Draw instructions to connect to WiFi
  drawInitializationScreen();

  // WiFiManager
  // Local intialization. Once its business is done, there is no need to keep it around
  WiFiManager wifiManager;

  // Uncomment and run it once, if you want to erase all the stored information
  // wifiManager.resetSettings();

  // wifiManager.setDebugOutput(false);

  wifiManager.setAPStaticIPConfig(IPAddress(8,8,8,8), IPAddress(10,0,1,1), IPAddress(255,255,255,0));

  const char* headText = "<h1>IcoDesk</h1><p>Congratulations! You are the owner of a brand new <b>IcoDesk</b>!</p><p>In order to connect your <b>IcoDesk</b> to the Internet, please enter the password of your Wi-Fi network.</p>";
  wifiManager.setCustomHeadElement(headText);
  wifiManager.setTitle("");

  std::vector<const char *> menu  = { "wifi" };
  wifiManager.setShowInfoUpdate(false);
  wifiManager.setShowInfoErase(false);
  wifiManager.setMenu(menu);

  wifiManager.autoConnect("IcoDeskWiFi");
  Serial.println("Connected.");


  // Persistent storage
  preferences.begin("icodesk", false); // Open read/write
  // preferences.clear(); // Uncomment to debug initialization process
  uuid = preferences.getString("uuid", "undefined");
  Serial.println(uuid.c_str());
  if (uuid == "undefined")
  {
    Serial.println("No UUID found. Fetching from server...");
    char* uuidURL = RandomUtils::concat(url, "/api/register");
    StaticJsonDocument<128> uuidDoc;
    ApiUtils::registerDevice(&uuidDoc, uuidURL);
    uuid = uuidDoc["uuid"].as<String>();
    Serial.println(uuid.c_str());
    preferences.putString("uuid", uuid.c_str());
  }
  preferences.end();

  // Get configuration
  getConfig();
  if (config.isNull())
  {
    Serial.println("Error: No config found");
    return 0;
  }

  JsonArray modulesArray = config["modules"].as<JsonArray>();

  uint8_t numberOfModules = 1;

  // Add (mandatory) config module
  JsonObject obj = modulesArray[0];
  modules[0] = new IcoMod_Config(&tft, colors, obj);

  for (JsonObject module : modulesArray)
  {
    if (numberOfModules >= sizeof(modules) / sizeof(modules[0])) break;
    if (IcoMod* instance = createModuleInstance(module))
      modules[numberOfModules++] = instance;
  }
  return numberOfModules;
}
}
#endif
