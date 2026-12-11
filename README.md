# PingPong KK3

KK3 tar den lokala webbsidan och WebSocket från KK2 och byter de två LED-utgångarna mot en övre och en undre motor. KK2:s historik och den ursprungliga LED-demon finns kvar i `pingpong-kk2/` och är oförändrad här.

Det här är en prototyp. Timeout vid utebliven kommunikation och stopp vid frånkoppling är programvaruskydd. Det är inte en industriellt certifierad säkerhetsfunktion, och det finns inget nödstopp i hårdvaran.

## KK2 och KK3

| | KK2 | KK3 |
| --- | --- | --- |
| Utgång | LED på GPIO14 och GPIO15 | Samma två ben, anslutna till två Adafruit 5648 |
| Sida | Ljusstyrka för två lysdioder | Övre och undre motor, 0–100 % PWM |
| Start | Lampan tänds först efter start | Motorerna snurrar först efter start. I stoppat läge gör reglagen inget |
| Timeout | Ungefär 60 sekunder utan kommando | Hjärtslag var 500 ms. Inget hjärtslag på mer än 2000 ms stoppar motorerna |
| Frånkoppling | Stopp när den sista sidan kopplar från | Styrsessionen stoppar direkt. Återanslutning startar inte om |

## Hårdvara

Värden som redan använts på testriggen. De är oförändrade i firmware:

- ESP32-S3. Arduino-ESP32 3.x använder `ledcAttach()` / `ledcWrite()`
- Övre motor på GPIO14, undre motor på GPIO15
- PWM 2000 Hz, 12 bitar, 0–4095
- Två Adafruit 5648. Motormatningen är 3,3 V, från en powerbank på 5 V via Electrokit EKM043
- ESP32, EKM043 och båda drivstegen har gemensam jord
- Procenttalet är en PWM-styrsignal, inte ett uppmätt varvtal
- Ingen mätning av laddningsnivå. Sidan visar varken batteri eller återstående drifttid

## Bygge

Webben ligger i `web/`:

```text
npm install
npm run build
python ../tools/deploy_web.py
```

`deploy_web.py` kopierar `web/dist` till `esp32/data`. Sidans resurser skickas med `Cache-Control: no-store`. Service Worker-cachen heter `kk3-motor-v1`, så att en gammal KK2-sida inte fortsätter styra den nya firmware.

Firmware ligger i `esp32/`. Bygg och ladda upp både firmware och LittleFS med PlatformIO-miljön `freenove_esp32s3`. Motormodulen kommer från `MotorController/MotorController.cpp`.

Serieportsprogrammen för testriggen ligger kvar för sig och startar inte Wi-Fi:

- `MotorPwmTest/`: versionen som redan flashats och provats med båda motorerna
- `MotorController/`: samma motorstyrning, med kommandon över serieporten

Ange `dtr=off,rts=off` vid seriell övervakning. Annars återställs kortet när porten öppnas.

## Användning

1. Anslut telefonen till Wi-Fi-nätet `PingPong-ESP32`, lösenord `pingpong123`. Byt lösenord innan användning utanför labbet.
2. Öppna `http://192.168.4.1` i webbläsaren.
3. Startknappen är avstängd när sidan inte är ansluten. Status visas som ej ansluten.
4. I stoppat läge kan reglage och förinställningar ändras. Motorerna står stilla.
5. Efter start rampar båda kanalerna mjukt upp till målet. Förinställningarna är flat 70/70, topspin 95/55 och backspin 55/95. De ska fortfarande kalibreras mot riktiga servar.
6. Stopp skriver genast 0 till båda PWM-utgångarna. Målet på reglagen finns kvar, men motorerna startar inte av sig själva.

Bara den först anslutna sidan får styra. Övriga sidor kan läsa status, men deras kommandon avvisas. När styrsidan kopplar från stannar motorerna. Man måste ansluta igen och trycka på start.

## WebSocket

Port 81. Textramarna är fortfarande kompakt JSON.

| Riktning | Ram | Verkan |
| --- | --- | --- |
| Webbläsare → kort | `{"t":"start","a":70,"b":70}` | Start. `a` och `b` kan utelämnas. Då används målet som redan sparats på kortet |
| Webbläsare → kort | `{"t":"stop"}` | Omedelbart stopp, högsta prioritet |
| Webbläsare → kort | `{"t":"level","a":70,"b":60}` | Sätter målet. När motorerna inte kör sparas bara värdet, och PWM förblir 0 |
| Webbläsare → kort | `{"t":"hb"}` | Hjärtslag, var 500 ms |
| Kort → webbläsare | `{"t":"hello","id":0,"ctrl":0}` | Den här anslutningens nummer och styrsessionens nummer |
| Kort → webbläsare | `{"t":"status",...}` | `state`, `running`, mål `a`/`b`, faktisk utsignal `au`/`al`, pulskvot `du`/`dl`, `ctrl` |
| Kort → webbläsare | `{"t":"reject","reason":"busy"}` | Inte den aktuella styrsessionen |

`a` och `b` ska vara heltal mellan 0 och 100, och de ska skickas som par. Ogiltig JSON, okända kommandon och felaktiga parametrar startar inte motorerna.

HTTP-vägarna `/api/status`, `/api/start`, `/api/motors` och `/api/stop` finns kvar. När en WebSocket-styrsession redan är aktiv svarar HTTP-start och hastighetsändring med 409. HTTP-stopp fungerar fortfarande.

## Säkerhet och energi

Allt detta körs på ESP32 och förlitar sig inte på webbläsaren ensam:

- PWM är 0 vid uppstart
- Om PWM-initieringen misslyckas förblir motorerna stoppade och sidan visar fel
- Styranslutningen stoppar omedelbart vid frånkoppling
- Under körning stoppar systemet också om varken hjärtslag eller kommando kommit på mer än 2000 ms
- Återanslutning återupptar inte körningen
- Stopp avbryter mjukstarten och skriver 0 direkt
- Mjukstarten ändras med 1 % var 25 ms och använder inte långa `delay()`
- Efter stopp är PWM 0, och motorerna tar inte längre någon driveffekt från styrningen

Hur stor andel energi som sparas, och hur länge driften räcker, har inte mätts.

## Test

Kommandon för båda motorerna över serieport har provats på hårdvaran. Ett test från telefonens webbsida till de fysiska motorerna är också godkänt: telefonen ansluter till `PingPong-ESP32`, och start, varvtalsändring och stopp i webbläsaren får båda motorerna att följa sidans kommandon.

Kontrollerat på telefon och motorer:

- Start och stopp
- Separat varvtal för övre respektive undre motor, samt båda samtidigt
- Flat, topspin och backspin
- Reglagen dras medan motorerna är stoppade, och de står stilla
- Wi-Fi stängs av, sidan stängs och telefonen läggs i bakgrunden
- Timeout för hjärtslag (sidans hjärtslag kan tillfälligt stängas av)
- Efter ny anslutning och efter omstart av ESP32 krävs ett nytt tryck på start
- Parametrar utanför intervallet 0–100
- Två telefoner med sidan öppen samtidigt

## Nuvarande begränsningar

- Motormatningen är 3,3 V, inte den slutliga lösningen på 12 V
- Inga sensorer för ström, temperatur, varvtal eller laddningsnivå
- Inget nödstopp i hårdvaran
- De förinställda varvtalen är inte kalibrerade mot riktiga servar
