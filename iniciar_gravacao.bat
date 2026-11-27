@echo off
chcp 65001 >nul
title Camara Fria - Gravacao do ensaio
cd /d "%~dp0"
set PYTHONIOENCODING=utf-8

rem acha o Python (py ou python)
set PY=
py -3 --version >nul 2>nul && set PY=py -3
if not defined PY python --version >nul 2>nul && set PY=python
if not defined PY (
  echo.
  echo  Python nao encontrado.
  echo  Instale em https://python.org marcando "Add Python to PATH" e rode de novo.
  echo.
  pause
  exit /b
)

echo.
echo  ================================================
echo   GRAVACAO DE ENSAIO - Camara Fria IoT
echo  ================================================
echo.
echo  Preparando as bibliotecas (so demora na 1a vez)...
%PY% -m pip install -q -r tools\requirements.txt
if errorlevel 1 (
  echo  Falha ao instalar as bibliotecas. Confira a internet e tente de novo.
  pause
  exit /b
)

echo.
set NOME=
set /p NOME= Nome do ensaio (ex.: ciclo, ensaio1, ensaio2) e Enter: 
if "%NOME%"=="" set NOME=ensaio1
echo.
echo  Gravando em: %CD%\%NOME%.csv
echo  NAO feche esta janela durante o ensaio.
echo  Para terminar: Ctrl+C e depois S.
echo.
%PY% tools\logger_mqtt.py "%NOME%.csv"
echo.
echo  Gravacao encerrada. Arquivo: %CD%\%NOME%.csv
pause
