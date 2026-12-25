@echo off

@echo ********************************************************************************
@echo 			SDK BR33			
@echo ********************************************************************************
@echo %date%

cd %~dp0

isd_download.exe -tonorflash -dev br33 -div8 -wait 300 -uboot uboot.boot -app app.bin -res p11_code.bin cfg_tool.bin -output-ufw update.ufw -ex_api_bin user_api.bin -output-ota-pup2-bin db_update.bin

pause
