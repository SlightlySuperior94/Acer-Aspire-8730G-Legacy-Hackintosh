@echo off
echo This puts Acer's own Setup menu back, 20 KB of the 2 MB chip.
echo After that the chip holds plain Acer BIOS 1.13 again.
echo Charger in, battery in. Do not touch anything until it restarts by itself.
echo That should take less than a minute.
echo If a red box appears, take a photo BEFORE you press a key.
echo If it stands still, do NOT turn the laptop off. Take a photo of the screen
echo and read If something goes wrong in the guide first.
echo To stop now, press Ctrl-C.
pause
ACERACDC
if errorlevel 255 goto go
echo STOP: Acer's check wants the charger in and the battery over 30 percent.
goto end
:go
phlash16 /x /s /mode=0 BB2-113.WPH
echo.
echo The flash tool came back without restarting the laptop, so something is wrong.
echo Leave the laptop ON and read If something goes wrong in the guide.
:end
