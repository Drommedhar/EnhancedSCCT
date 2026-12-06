@echo off

echo Compiling scripts for Enhanced SCCT

cd .\System\
SplinterCell3.exe -ucc
set RESULT=%ERRORLEVEL%
cd ..

if %RESULT%==0 (
	echo Finished compiling Enhanced SCCT
) else (
	echo Compile failed
)

PAUSE