#define APPLE_GUID { 0x7C436110, 0xAB2A, 0x4BBB, { 0xA8, 0x80, 0xFE, 0x41, 0x99, 0x5C, 0x9F, 0x82 } }
#define FLAG_NAME  L"start-without-caches"
#define REC_PATH   L"\\NVRAM\\hibernate.rec"
#define REC_MAGIC  "HIBREC01"
#define REC_READY  0x59444152      // "RADY"
#define REC_USED   0x44455355      // "USED"
#pragma pack(push, 1)
typedef struct {                   // 512 bytes: one sector, so a change is there or not, never half
  CHAR8  Magic[8];
  UINT32 State;
  UINT16 ImageLen, BootLen;        // boot-image, then Boot0082, in Data
  UINT8  Data[492];
  UINT32 Crc;                      // CRC-32 of ImageLen to the end of Data
} HIB_REC;
#pragma pack(pop)
STATIC_ASSERT (sizeof (HIB_REC) == 512, "one sector");
