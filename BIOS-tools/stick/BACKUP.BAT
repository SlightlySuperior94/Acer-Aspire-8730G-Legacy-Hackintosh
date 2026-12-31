@echo off
READCHIP
if errorlevel 2 goto chk
if errorlevel 1 goto end
:chk
echo.
echo Comparing the copy with Acer's BIOS 1.13. This takes a moment.
CHECK >> BACKUP.LOG
if errorlevel 1 goto bad
echo CHECK: your chip matches Acer BIOS 1.13. The copy is good.
echo Now copy OLD.ROM from this stick to another computer and keep it there.
echo It holds your serial number, so don't share it.
echo After that you can use FLASH.
goto end
:bad
echo CHECK found a difference. Do not use FLASH. The details are in BACKUP.LOG:
echo.
TYPE BACKUP.LOG
:end
