@echo off

@echo ********************************************************************************
@echo BR33 OTA LOADER
@echo ********************************************************************************
@echo %date%

cd /d %~dp0

set OTA_LOADER_PACKER=ota_loader.exe
set UBOOT_PACKER=uboot_package.exe


%OTA_LOADER_PACKER% 0x7EF8000 uart_ota2.bin -1 ram 0x7EC2000 ut2_sec_ota.bin nocompression ram
%UBOOT_PACKER% --info ota_loader.version --uboot ota.bin --output ota.bin