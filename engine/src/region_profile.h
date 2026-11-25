#ifndef HPGOF_REGION_PROFILE_H
#define HPGOF_REGION_PROFILE_H
/* An app contains statically translated code for exactly one executable:
 * Harry Potter and the Goblet of Fire, NTSC-US, title 0x45410077, XDK 5849. */
#define HPGOF_XBE_SIZE 3371008ull
#define HPGOF_REGION_NAME "NTSC-US"
#define HPGOF_XBE_SHA1 "494e91e24b789a2f87698d7b987b7b44a20301aa"
#define HPGOF_ENTRY_POINT 0x000F3863u
/* The DSOUND library section (virtual address, virtual size): its MmGetPhysicalAddress callers are tagged for the APU. */
#define HPGOF_DSOUND_LO 0x002A9D00u
#define HPGOF_DSOUND_SIZE 37844u
#endif
