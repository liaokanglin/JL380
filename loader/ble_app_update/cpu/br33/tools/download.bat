
@echo off

@echo ********************************************************************************
@echo BR33 OTA LOADER
@echo ********************************************************************************
@echo %date%

cd /d %~dp0

set OBJDUMP=C:\JL\pi32\bin\llvm-objdump.exe
set OBJCOPY=C:\JL\pi32\bin\llvm-objcopy.exe
set TARGET_ELF=sdk.elf

set OTA_LOADER_PACKER=ota_loader.exe
set UBOOT_PACKER=uboot_package.exe

echo %TARGET_ELF%

set PROJECT_TYPE=ble_app_ota

%OBJCOPY% -O binary -j .text %TARGET_ELF% %PROJECT_TYPE%_bank0.bin
%OBJCOPY% -O binary -j .ver_tag %TARGET_ELF% ota_loader_ver.bin
%OBJCOPY% -O binary -j .version %TARGET_ELF% ota_loader.version
%OBJDUMP% -D -address-mask=0x7ffffff -print-imm-hex -print-dbg -mcpu=r3 %TARGET_ELF% > ota_loader.lst
%OBJDUMP% -section-headers -address-mask=0x7ffffff %TARGET_ELF%

echo %PROJECT_TYPE%
copy /b %PROJECT_TYPE%_bank0.bin + p11_code_ble_app_debug.bin %PROJECT_TYPE%.bin

::%OTA_LOADER_PACKER% 0x7EC2000 %PROJECT_TYPE%.bin compression ram
%OTA_LOADER_PACKER% 0x7EC2000 %PROJECT_TYPE%.bin -1 ram
%UBOOT_PACKER% --info ota_loader.version --uboot ota.bin --output ota.bin
