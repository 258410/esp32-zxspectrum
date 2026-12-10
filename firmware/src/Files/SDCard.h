#pragma once

#include <freertos/FreeRTOS.h>
#include <driver/sdmmc_types.h>
#include <driver/sdmmc_host.h>
#include <driver/sdspi_host.h>

class SDCard
{
private:
  bool _isMounted = false;
  std::string m_mountPoint;
  sdmmc_card_t *m_card = nullptr;
  sdmmc_host_t m_host = SDSPI_HOST_DEFAULT();
  SemaphoreHandle_t m_mutex = nullptr;
  int m_sector_size = 0;
  int m_sector_count = 0;
public:
  static constexpr const char* DEFAULT_MOUNT_POINT = "/sdcard";
  bool isMounted() { return _isMounted; }
  const char *mountPoint() {
    return m_mountPoint.c_str();
  }
  SDCard(const char *mountPoint, gpio_num_t miso, gpio_num_t mosi, gpio_num_t clk, gpio_num_t cs);
  bool writeSectors(uint8_t *src, size_t start_sector, size_t sector_count);
  bool readSectors(uint8_t *dst, size_t start_sector, size_t sector_count);
  size_t getSectorSize() { return m_sector_size; }
  size_t getSectorCount() { return m_sector_count; }
  bool getSpace(uint64_t &total, uint64_t &used);
  ~SDCard();
};