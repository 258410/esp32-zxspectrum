/*=====================================================================
 * ZX Spectrum emulator firmware for the Lilka handheld
 *
 * (C) 2019 Alvaro Alea Fernandez
 *
 * This program is free software; redistributable under the terms of
 * the GNU General Public License Version 2
 *
 * Based on the Aspectrum emulator Copyright (c) 2000 Santiago Romero Iglesias

 *======================================================================
 */
#include "Serial.h"
#include <esp_err.h>
#include <cerrno>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <sstream>
#include <sys/stat.h>
#include "SPI.h"
#include "AudioOutput/I2SOutput.h"
#include "Emulator/snaps.h"
#include "Emulator/spectrum.h"
#include "Files/Files.h"
#include "Files/Settings.h"
#include "Screens/NavigationStack.h"
#include "Screens/MainMenuScreen.h"
#include "Screens/EmulatorScreen.h"
#include "Screens/ErrorScreen.h"
#include "Input/LilkaButtons.h"
#include "TFT/TFTDisplay.h"
#include "TFT/ST7789.h"
#include "SerialInterface/PacketHandler.h"
#include "SerialInterface/SerialTransport.h"

extern "C" bool verifyRollbackLater()
{
  return true;
}

static bool consumeSelectedGame(std::string &gamePath, std::string &error)
{
  constexpr const char *selectionPath = "/sdcard/lilka-zxspectrum/selected-game.txt";
  errno = 0;
  FILE *selectionFile = std::fopen(selectionPath, "r");
  if (!selectionFile)
  {
    if (errno != ENOENT)
    {
      error = "Cannot read game selection";
    }
    return false;
  }

  char filename[256] = {};
  if (!std::fgets(filename, sizeof(filename), selectionFile))
  {
    error = "Empty game selection";
  }
  else
  {
    filename[std::strcspn(filename, "\r\n")] = '\0';
    if (std::fgetc(selectionFile) != EOF || std::ferror(selectionFile))
    {
      error = "Invalid game selection";
    }
  }

  if (std::fclose(selectionFile) != 0 && error.empty())
  {
    error = "Cannot close game selection";
  }
  if (std::remove(selectionPath) != 0 && error.empty())
  {
    error = "Cannot clear game selection";
  }
  if (!error.empty())
  {
    return false;
  }

  const size_t filenameLength = std::strlen(filename);
  if (filenameLength < 4 || std::strchr(filename, '/') || std::strchr(filename, '\\'))
  {
    error = "Invalid game filename";
    return false;
  }

  char extension[4] = {
      static_cast<char>(std::tolower(static_cast<unsigned char>(filename[filenameLength - 3]))),
      static_cast<char>(std::tolower(static_cast<unsigned char>(filename[filenameLength - 2]))),
      static_cast<char>(std::tolower(static_cast<unsigned char>(filename[filenameLength - 1]))),
      '\0'};
  if (filename[filenameLength - 4] != '.' || std::strcmp(extension, "z80") != 0)
  {
    error = "Selected file is not Z80";
    return false;
  }

  gamePath = std::string("/sdcard/lilka-zxspectrum/z80/") + filename;
  struct stat gameStatus;
  if (stat(gamePath.c_str(), &gameStatus) != 0 || !S_ISREG(gameStatus.st_mode))
  {
    error = "Selected game not found";
    return false;
  }
  return true;
}

void SerialInterfaceTask(void *arg) {
  PacketHandler *packetHandler = (PacketHandler *) arg;
  while(true) {
    packetHandler->loop();
    vTaskDelay(1);
  }
}

void setup(void)
{
  pinMode(TFT_CS, OUTPUT);
  digitalWrite(TFT_CS, HIGH);
  pinMode(SD_CARD_CS, OUTPUT);
  digitalWrite(SD_CARD_CS, HIGH);
  delay(100);
  Serial.begin(115200);
  // for(int i = 0; i < 5; i++) {
  //   BusyLight bl;
  //   vTaskDelay(pdMS_TO_TICKS(1000));
  //   Serial.println("Booting...");
  // }
  // print out avialable ram
  Serial.printf("Free heap: %d\n", ESP.getFreeHeap());
  Serial.printf("Free PSRAM: %d\n", ESP.getFreePsram());
  Serial.println("Starting up");
  Serial.println("Starting up SPI");
  // Initialize SPI
  spi_bus_config_t buscfg = {
      .mosi_io_num = TFT_MOSI,
      .miso_io_num = TFT_MISO,
      .sclk_io_num = TFT_SCLK,
      .quadwp_io_num = -1,
      .quadhd_io_num = -1,
      .data4_io_num = -1,
      .data5_io_num = -1,
      .data6_io_num = -1,
      .data7_io_num = -1,
      .max_transfer_sz = 65535,
      .flags = SPICOMMON_BUSFLAG_MASTER,
      //.isr_cpu_id = ESP_INTR_CPU_AFFINITY_1,
      .intr_flags = 0,
  };
  ESP_ERROR_CHECK(spi_bus_initialize(TFT_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO));
  Serial.println("SPI initialized");
  Display *tft = new ST7789(TFT_CS, TFT_DC, TFT_RST, TFT_BL, TFT_WIDTH, TFT_HEIGHT);
  // Initialize the shared-bus SD card only after the display has completed startup.
  SDCard *sdFileSystem = new SDCard(
      SDCard::DEFAULT_MOUNT_POINT,
      SD_CARD_MISO,
      SD_CARD_MOSI,
      SD_CARD_CLK,
      SD_CARD_CS);
  FilesImplementation<SDCard> *sdFiles = new FilesImplementation<SDCard>(sdFileSystem);
  FlashLittleFS *littleFsFileSystem = new FlashLittleFS(FlashLittleFS::DEFAULT_MOUNT_POINT);
  FilesImplementation<FlashLittleFS> *littleFsFiles = new FilesImplementation<FlashLittleFS>(littleFsFileSystem);

  IFiles *files = new UnifiedStorage(littleFsFiles, sdFiles);
  ISettings *settings = new Settings(littleFsFiles);
  // navigation stack
  NavigationStack *navigationStack = new NavigationStack(tft);
  // i2s speaker pins
  i2s_pin_config_t i2s_speaker_pins = {
      .bck_io_num = I2S_SPEAKER_SERIAL_CLOCK,
      .ws_io_num = I2S_SPEAKER_LEFT_RIGHT_CLOCK,
      .data_out_num = I2S_SPEAKER_SERIAL_DATA,
      .data_in_num = I2S_PIN_NO_CHANGE};
  AudioOutput *audioOutput = new I2SOutput(I2S_NUM_1, i2s_speaker_pins, settings);
  LilkaButtons *lilkaButtons = new LilkaButtons(
      [&](SpecKeys key, bool down)
      { navigationStack->updateKey(key, down); },
      [&](SpecKeys key)
      { navigationStack->pressKey(key); });
  lilkaButtons->start();
  audioOutput->start(15625);
  // create the directory structure
  if (!files->createDirectory("/snapshots"))
  {
    Serial.println("Failed to create /snapshots directory");
  }
  MainMenuScreen menuPicker(*tft, audioOutput, files, sdFiles);
  navigationStack->push(&menuPicker);
  std::string selectedGamePath;
  std::string selectionError;
  if (consumeSelectedGame(selectedGamePath, selectionError))
  {
    EmulatorScreen *emulatorScreen = new EmulatorScreen(*tft, audioOutput, files);
    emulatorScreen->run(selectedGamePath, models_enum::SPECMDL_48K);
    navigationStack->push(emulatorScreen);
  }
  else if (!selectionError.empty())
  {
    ErrorScreen *errorScreen = new ErrorScreen(
        {"Game launch failed", selectionError},
        *tft,
        audioOutput,
        files);
    navigationStack->push(errorScreen);
  }
  // Start the serial interface.
  SerialTransport *serialTransport = new SerialTransport();
  PacketHandler *packetHandler = new PacketHandler(*serialTransport);

  xTaskCreatePinnedToCore(
    SerialInterfaceTask,
    "SerialInterface",
    16384,
    packetHandler,
    1,
    nullptr,
    1
  );

  Serial.println("Running on core: " + String(xPortGetCoreID()));
  // use the boot pin to open the emulator menu
  pinMode(0, INPUT_PULLUP);
  // just keep running
  bool bootButtonWasPressed = false;
  while (true)
  {
    vTaskDelay(100 / portTICK_PERIOD_MS);
    if (digitalRead(0) == LOW)
    {
      navigationStack->updateKey(SPECKEY_MENU, true);
      bootButtonWasPressed = true;
    }
    else if (bootButtonWasPressed)
    {
      navigationStack->updateKey(SPECKEY_MENU, false);
      navigationStack->pressKey(SPECKEY_MENU);
      bootButtonWasPressed = false;
    }
  }
}

unsigned long frame_millis;
void loop()
{
}
