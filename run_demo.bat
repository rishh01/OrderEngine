@echo off
echo Starting Order Book Engine Demo...
echo.
echo Connect via: telnet localhost 8080
echo Send JSON orders or use console commands
echo.
echo Example orders:
echo {"side":"buy","price":100.50,"quantity":1000}
echo {"side":"sell","price":100.45,"quantity":500}
echo.
echo Commands: 'quit', 'stats'
echo.
order_engine.exe 8080
pause 