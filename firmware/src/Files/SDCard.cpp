#include <Arduino.h>
#include "Serial.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "SDCard.h"
#include "ff.h"
#include "diskio.h"

SDCard::SDCard(const char *mountPoint, gpio_num_t miso, gpio_num_t mosi, gpio_num_t clk, gpio_num_t cs)
    : m_mountPoint(mountPoint)
{
#ifdef SD_CARD_MAX_FREQ_KHZ
  m_host.max_freq_khz = SD_CARD_MAX_FREQ_KHZ;
#endif
#ifdef SD_CARD_SPI_HOST
  m_host.slot = SD_CARD_SPI_HOST;
#endif

  esp_vfs_fat_sdmmc_mount_config_t mount_config = {
      .format_if_mount_failed = false,
      .max_files = 5,
      .allocation_unit_size = 16 * 1024};

  Serial.printf("SD init: mount=%s, host=%d, SPI bus shared=%d\n",
                mountPoint, m_host.slot,
#ifdef SD_CARD_SHARE_SPI_BUS
                1
#else
                0
#endif
  );
  Serial.printf("SD init: pins MISO=%d MOSI=%d CLK=%d CS=%d, max_freq=%u kHz\n",
                miso, mosi, clk, cs, static_cast<unsigned>(m_host.max_freq_khz));
  esp_log_level_set("sdspi_transaction", ESP_LOG_DEBUG);
  const unsigned long mount_started = millis();

  sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
  slot_config.gpio_cs = cs;
  slot_config.host_id = spi_host_device_t(m_host.slot);

  esp_err_t ret = esp_vfs_fat_sdspi_mount(
      mountPoint, &m_host, &slot_config, &mount_config, &m_card);
  if (ret != ESP_OK)
  {
    Serial.printf("SD init failed in SPI-device/card-init/FAT-mount step after %lu ms: %s (0x%x)\n",
                  millis() - mount_started, esp_err_to_name(ret), static_cast<unsigned>(ret));
    if (ret == ESP_FAIL)
    {
      Serial.println("Failed to mount filesystem. "
                     "If you want the card to be formatted, set the EXAMPLE_FORMAT_IF_MOUNT_FAILED menuconfig option.");
    }
    else
    {
      Serial.printf("Failed to initialize the card (%s). "
                    "Make sure SD card lines have pull-up resistors in place.\n",
                    esp_err_to_name(ret));
    }
    return;
  }

  Serial.printf("SD init: SPI device, card initialization, and FAT mount succeeded in %lu ms\n",
                millis() - mount_started);
  Serial.printf("SDCard mounted at: %s\n", mountPoint);
  sdmmc_card_print_info(stdout, m_card);
  _isMounted = true;
  m_sector_count = m_card->csd.capacity;
  m_sector_size = m_card->csd.sector_size;
  m_mutex = xSemaphoreCreateMutex();
}

SDCard::~SDCard()
{
  if (_isMounted)
  {
    esp_vfs_fat_sdcard_unmount(m_mountPoint.c_str(), m_card);
  }
}

bool SDCard::writeSectors(uint8_t *src, size_t start_sector, size_t sector_count)
{
  if (!_isMounted || m_card == nullptr || m_mutex == nullptr)
  {
    return false;
  }
  xSemaphoreTake(m_mutex, portMAX_DELAY);
#ifndef SD_CARD_DISABLE_GPIO2_ACTIVITY
  digitalWrite(GPIO_NUM_2, HIGH);
#endif
  esp_err_t res = sdmmc_write_sectors(m_card, src, start_sector, sector_count);
#ifndef SD_CARD_DISABLE_GPIO2_ACTIVITY
  digitalWrite(GPIO_NUM_2, LOW);
#endif
  xSemaphoreGive(m_mutex);
  return res == ESP_OK;
}

bool SDCard::readSectors(uint8_t *dst, size_t start_sector, size_t sector_count)
{
  if (!_isMounted || m_card == nullptr || m_mutex == nullptr)
  {
    return false;
  }
  xSemaphoreTake(m_mutex, portMAX_DELAY);
#ifndef SD_CARD_DISABLE_GPIO2_ACTIVITY
  digitalWrite(GPIO_NUM_2, HIGH);
#endif
  esp_err_t res = sdmmc_read_sectors(m_card, dst, start_sector, sector_count);
#ifndef SD_CARD_DISABLE_GPIO2_ACTIVITY
  digitalWrite(GPIO_NUM_2, LOW);
#endif
  xSemaphoreGive(m_mutex);
  return res == ESP_OK;
}

bool SDCard::getSpace(uint64_t &total, uint64_t &used)
{
  if (!_isMounted)
  {
    return false;
  }

  const size_t sectorSize = m_sector_size > 0 ? m_sector_size : 512;
  total = static_cast<uint64_t>(m_sector_count) * sectorSize;

  FATFS *fs;
  DWORD free_clusters = 0;
  char driveStr[3] = {'0', ':', 0};
  FRESULT res = f_getfree(driveStr, &free_clusters, &fs);
  if (res == FR_OK)
  {
    const uint64_t total_clusters = static_cast<uint64_t>(fs->n_fatent - 2);
    const uint64_t cluster_size = static_cast<uint64_t>(fs->csize) * sectorSize;
    const uint64_t total_size = total_clusters * cluster_size;
    const uint64_t free_size = static_cast<uint64_t>(free_clusters) * cluster_size;

    if (total_size > 0 && free_size <= total_size)
    {
      total = total_size;
      used = total_size - free_size;
      return true;
    }
  }

  used = 0;
  return true;
}
