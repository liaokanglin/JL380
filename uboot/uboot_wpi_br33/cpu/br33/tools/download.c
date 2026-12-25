// *INDENT-OFF*
#include "maskrom_stubs.h"

#if defined(__APP_UBOOT)
#include "download_uboot.c"
#elif defined(__APP_LOADER)
#include "download_loader.c"
#elif defined(__APP_OTA)
#include "download_ota_loader.c"
#else
#error "app not found"
#endif

mv sdk.elf* output/
mv sdk.map output/

