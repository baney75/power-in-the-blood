/* What the board tells a computer it is: a serial cable, and a drive with the Bible on it. */
#include "book.h"
#include "pico/unique_id.h"
#include "tusb.h"

static const tusb_desc_device_t device = {
  .bLength = sizeof device, .bDescriptorType = TUSB_DESC_DEVICE, .bcdUSB = 0x0200,
  .bDeviceClass = TUSB_CLASS_MISC, .bDeviceSubClass = MISC_SUBCLASS_COMMON, .bDeviceProtocol = MISC_PROTOCOL_IAD,
  .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE, .idVendor = 0x2E8A, .idProduct = 0x000A, .bcdDevice = 0x0110,
  .iManufacturer = 1, .iProduct = 2, .iSerialNumber = 3, .bNumConfigurations = 1
};
enum { CABLE, CABLE_DATA, DRIVE, PARTS };
#define LENGTH (TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_MSC_DESC_LEN)
static const uint8_t configuration[] = {
  TUD_CONFIG_DESCRIPTOR(1, PARTS, 0, LENGTH, 0, 250),
  TUD_CDC_DESCRIPTOR(CABLE, 4, 0x81, 8, 0x02, 0x82, 64),
  TUD_MSC_DESCRIPTOR(DRIVE, 5, 0x03, 0x83, 64),
};
const uint8_t *tud_descriptor_device_cb(void) { return (const uint8_t *)&device; }
const uint8_t *tud_descriptor_configuration_cb(uint8_t i) { (void)i; return configuration; }
const uint16_t *tud_descriptor_string_cb(uint8_t i, uint16_t language) {
  static uint16_t d[34];
  static char id[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
  const char *const s[] = { "", "Power in the Blood", "Holy Bible", id, "Type a verse", "The Bible" };
  unsigned n = 0;
  (void)language;
  if (i >= sizeof s / sizeof *s) return 0;
  if (!i) d[++n] = 0x0409;
  else {
    pico_get_unique_board_id_string(id, sizeof id);
    while (s[i][n] && n < 32) { d[n + 1] = (uint8_t)s[i][n]; n++; }
  }
  d[0] = (uint16_t)(TUSB_DESC_STRING << 8 | (2 * n + 2));
  return d;
}

/* ---- The drive ---- */

void tud_msc_inquiry_cb(uint8_t lun, uint8_t vendor[8], uint8_t product[16], uint8_t version[4]) {
  (void)lun;
  memcpy(vendor, "Free    ", 8);
  memcpy(product, "Holy Bible      ", 16);
  memcpy(version, "1.0 ", 4);
}
bool tud_msc_test_unit_ready_cb(uint8_t lun) { (void)lun; return true; }
void tud_msc_capacity_cb(uint8_t lun, uint32_t *blocks, uint16_t *size) { (void)lun; *blocks = pw_disk_blocks; *size = 512; }
bool tud_msc_is_writable_cb(uint8_t lun) { (void)lun; return false; }
int32_t tud_msc_read10_cb(uint8_t lun, uint32_t block, uint32_t offset, void *to, uint32_t n) {
  (void)lun;
  if (block >= pw_disk_blocks) return -1;
  pw_disk_read(block, offset, to, n);
  return (int32_t)n;
}
int32_t tud_msc_write10_cb(uint8_t lun, uint32_t block, uint32_t offset, uint8_t *from, uint32_t n) {
  (void)lun; (void)block; (void)offset; (void)from; (void)n;
  return -1;
}
int32_t tud_msc_scsi_cb(uint8_t lun, uint8_t const command[16], void *b, uint16_t n) {
  (void)command; (void)b; (void)n;
  tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x20, 0);
  return -1;
}
