@echo off
chcp 65001 >nul
title Camara Fria - Analise do ensaio
cd /d "%~dp0"
set PYTHONIOENCODING=utf-8

set PY=
py -3 --version >nul 2>nul && set PY=py -3
if not defined PY python --version >nul 2>nul && set PY=python
if not defined PY (
  echo  Python nao encontrado. Instale em https://python.org marcando "Add Python to PATH".
  pause
  exit /b
)
%PY% -m pip install -q -r tools\requirements.txt

echo.
echo  Arquivos de ensaio nesta pasta:
for %%f in (*.csv) do if /i not "%%f"=="anotacoes.csv" echo     %%~nf
echo.
set NOME=
set /p NOME= Nome do ensaio a analisar (sem .csv) e Enter: 
if "%NOME%"=="" set NOME=ensaio1
if not exist "%NOME%.csv" (
  echo  Nao achei %NOME%.csv nesta pasta.
  pause
  exit /b
)

set SAIDA=resultado_%NOME%.txt
echo Resultado do ensaio %NOME% > "%SAIDA%"

if exist anotacoes.csv (
  echo.
  echo  ===== MATRIZ DE DECISAO =====
  echo. >> "%SAIDA%"
  echo ===== MATRIZ DE DECISAO ===== >> "%SAIDA%"
  %PY% tools\matriz_decisao.py "%NOME%.csv" anotacoes.csv >> "%SAIDA%" 2>&1
) else (
  echo.
  echo  Sem anotacoes.csv: pulando a matriz de decisao.
)

echo.
echo  ===== PREVISAO E RUL =====
echo. >> "%SAIDA%"
echo ===== PREVISAO 15 MIN (h1) ===== >> "%SAIDA%"
%PY% tools\analise.py "%NOME%.csv" h1 --aquecendo --png "grafico_%NOME%_15min.png" >> "%SAIDA%" 2>&1
echo. >> "%SAIDA%"
echo ===== PREVISAO 30 MIN (h2) ===== >> "%SAIDA%"
%PY% tools\analise.py "%NOME%.csv" h2 --aquecendo --png "grafico_%NOME%_30min.png" >> "%SAIDA%" 2>&1

type "%SAIDA%"
echo.
echo  Salvo em:
echo     %CD%\%SAIDA%
if exist "grafico_%NOME%_15min.png" echo     %CD%\grafico_%NOME%_15min.png
if exist "grafico_%NOME%_30min.png" echo     %CD%\grafico_%NOME%_30min.png
echo.
pause
