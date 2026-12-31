/* AspireSMC 2.7 - storage: the SD card reader, the startup disk and the optical drive (registry + mounted file
 * systems only, no kext of ours). Shared by the preference pane (Storage tab) and the menu bar app (Eject item). */
#ifndef MON_STORE_H
#define MON_STORE_H
#include "mon_model.h"

typedef struct MonStore {
	/* SD card reader: Ricoh R5C822 (PCI 1180:0822, the SD function of the 09.x card bus device) */
	int sd_found;                          /* the PCI function is there */
	char sd_driver[40];                    /* driver class on it: "AppleSDXC" (VoodooSDHC-5920G, 10.6+), "IOSDHCIBlockDevice"
	                                          (10.5), "VoodooSDHC" (stock build); "" none */
	int sd_card;                           /* 1 a card is in (media published), 0 empty, MON_NA no driver */
	long long sd_bytes;                    /* the card's size */
	int sd_writable;                       /* IOMedia Writable: 1, 0 (lock switch), MON_NA */
	char sd_bsd[16];                       /* "disk2" */
	char sd_mnt[256];                      /* first mounted volume on it ("/Volumes/NIKON"), "" not mounted */
	char sd_fs[16];                        /* its file system ("msdos", "hfs", "exfat") */
	int sd_mounts;                         /* volumes mounted from the card */
	/* ports7b: the reader of any laptop (PCI SD host, Realtek / O2 Micro / Alcor / JMicron / Ricoh, USB card reader) */
	char sd_name[48];                      /* "Realtek RTS525A", "Ricoh R5C822", "Realtek USB card reader" */
	uint32_t sd_vid, sd_did;               /* its PCI or USB vendor and device id, 0 not known */
	int sd_usb;                            /* 1 a USB card reader */
	/* startup disk */
	char boot_bsd[16];                     /* whole disk of "/" ("disk0") */
	char boot_name[64];                    /* "OWC Mercury Electra 6G SSD" (Device Characteristics / Product Name) */
	char boot_bus[24];                     /* "SATA", "USB", "FireWire" (Protocol Characteristics / Physical Interconnect) */
	int boot_ssd;                          /* 1 solid state, 0 rotational, MON_NA unknown (Medium Type: 10.7+) */
	char boot_fs[16];                      /* "hfs" */
	long long boot_disk_bytes;             /* the whole disk */
	/* optical drive (the Blu-ray / DVD drive on the PATA channel) */
	int odd_found;
	char odd_name[64];                     /* "HL-DT-ST BD-RE GGW-H20N" */
	int odd_disc;                          /* 1 disc in, 0 none, MON_NA no drive */
	char odd_mnt[256];
	/* ports7b: Thunderbolt (Intel controller, USB4) or, without one, USB-C port controllers */
	int tb_found;                          /* 1 a Thunderbolt / USB4 controller (or, asleep, its chip) is on the bus */
	char tb_name[48];                      /* "Intel Alpine Ridge (DSL6340)" */
	char tb_driver[48];                    /* IOThunderboltController's class (or the first driver on it), "" none */
	int tb_awake;                          /* 1 on, 0 asleep (powered down until something is plugged in), MON_NA */
	int tb_devices;                        /* Thunderbolt devices plugged in (switches below the root), MON_NA */
	char tb_ids[64];                       /* "8086:1575 8086:1576 8086:15B5": the chip's PCI functions */
	int tc_ports;                          /* USB-C port controllers (no Thunderbolt), 0 none */
} MonStore;

void mon_store_read(MonStore *s);
void mon_store_sd_text(const MonStore *s, char *out, size_t n);   /* "Card in · 16 GB", "No card", "No driver", "Not found" */
const char *mon_store_name(const char *mnt);                       /* last path component ("NIKON"), "" for "" */
void mon_store_size(long long bytes, char *out, size_t n);
int mon_store_mnt_of(const char *bsd, char *mnt, size_t n);       /* 3.4.5: where /dev/<bsd> is mounted; 0 not mounted */         /* decimal, as the Finder: "15.9 GB", "512 MB" */

#endif
