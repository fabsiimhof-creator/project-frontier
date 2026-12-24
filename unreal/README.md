# Project Frontier – Phase 1

First-Person-Spiel für **Unreal Engine 5.8** (C++). Du startest allein im Wald, sammelst Material, fällst Bäume und baust dein Dorf.

## Starten

1. **Unreal Engine 5.8** im Epic Games Launcher installieren (Bibliothek → Engine-Versionen).
2. **Visual Studio 2026** (kostenlose Community-Ausgabe) installieren. Im Installer die Arbeitslast **„Spieleentwicklung mit C++“** anhaken und rechts die Unreal-Komponenten mitnehmen.
3. Das ZIP in einen kurzen Pfad **ohne Leerzeichen und Umlaute** entpacken, z. B. `C:\Spiele\ProjectFrontier`.
4. `ProjectFrontier.uproject` doppelklicken. Auf die Frage, ob fehlende Module gebaut werden sollen, **Ja** wählen. Das dauert einige Minuten.
5. Der Editor öffnet sich und richtet das Projekt ein (Texturen, Sounds, Materialien). Am Ende erscheint „Alles importiert“. Danach warten, bis die Shader unten rechts fertig sind.
6. Neben dem Play-Knopf auf die drei Punkte klicken, **Standalone Game** wählen und starten.

Der leere Level im Editor ist richtig so: Wald, Fluss und Licht entstehen erst beim Start.

**ESC:** Im Modus „Selected Viewport“ beendet ESC das Spiel, das ist eine Editor-Funktion. Nimm dort **P** für das Pausemenü. In „Standalone Game“ funktioniert ESC normal.

## Steuerung

| Taste | Funktion |
|---|---|
| WASD, Maus | Bewegen, umsehen |
| Umschalt, Leertaste | Rennen, springen |
| E | Sammeln, Türen, Lager, Werkbank, Feuer |
| Linke Maustaste | Schlagen, Werkzeug, Bauteil setzen |
| 1–8, Mausrad | Schnellleiste |
| I | Inventar und Herstellen |
| B | Baumodus |
| R, Mausrad | Bauteil drehen |
| Rechte Maustaste | Platzierung abbrechen, Beeren und Pilze essen |
| X | Bauteil abreißen (Holzhammer in der Hand) |
| F5 | Schnell speichern |
| ESC oder P | Pausemenü |

## Die ersten Minuten

1. Äste, Steine und Pflanzenfasern mit E sammeln.
2. I drücken, **Steinbeil** herstellen (2 Äste, 2 Steine, 3 Fasern).
3. Baum anvisieren, linke Maustaste halten. Nach dem Sturz die Stammstücke mit E einsammeln.
4. Aus Holz **Planken** herstellen.
5. B drücken: Fundament, Wände, Wand mit Tür, Dach. Alles rastet ein.
6. Mit Level 2 kommen Axt, Werkbank, Fenster, Giebel und Zaun, mit Level 3 Treppe, Tor und Holzhaus, mit Level 4 das Lagerhaus.

Links oben steht immer das nächste Ziel.

## Speichern

Automatisch alle 90 Sekunden, kurz nach dem Bauen und Fällen und beim Beenden. Datei: `Saved/SaveGames/Frontier.sav`.

## Fotorealistische Bäume einsetzen

Alle Modelle erzeugt das Spiel selbst. Für echte Scan-Qualität:

1. Im Editor über **Fab** Bäume, Felsen und Gras laden (auf die Lizenz achten).
2. **Edit → Project Settings → Game → Frontier Assets** öffnen.
3. Meshes in die Listen eintragen (Nadelbäume, Birken, Eichen, Felsen, Gras). Es müssen Static Meshes sein, der Ursprung am Stammfuß.

Fällen, Speichern und Kollisionsprüfung beim Bauen funktionieren damit weiter. Die Stammdicke für Treffer kommt aus `FFrontierModels::TrunkRadius`.

## Erweitern

| Was | Wo |
|---|---|
| Gegenstände, Rezepte, Kosten, Level, Ziele | `FrontierDatabase.cpp` |
| Neues Gebäude (Brunnen, Bauernhof …) | `Build(...)` in `FrontierDatabase.cpp` + Modell in `FrontierModels.cpp` + Icon `T_Icon_<Id>.png` |
| Einrasten und Bauregeln | `FrontierBuilding.cpp` |
| Gelände, Baumdichte, Fluss | `FrontierTerrain.cpp` |
| Bewegung, Schlagen, Hände | `FrontierCharacter.cpp` |
| Menüs | `FrontierHUD.cpp` |
| Spielstand | `FrontierSave.h` |

Neue Bauteile erscheinen automatisch im Baumenü, werden gespeichert und über das Level freigeschaltet.

## Als EXE verpacken

**Platforms → Windows → Package Project**. Vorher das Projekt einmal im Editor öffnen, damit die importierten Assets vorhanden sind.

## Wenn etwas klemmt

| Problem | Lösung |
|---|---|
| „could not be compiled“ | Rechtsklick auf die `.uproject` → *Generate Visual Studio project files*, die Projektmappe öffnen, *Development Editor* / *Win64* wählen, F7. Die erste Zeile mit `error` zeigt die Ursache. |
| „Unable to find valid C++ toolchain“ | Im Visual Studio Installer die in der Meldung genannte MSVC-Version nachinstallieren. |
| Alles einfarbig | Import lief nicht durch. Output Log nach `Frontier-Import` durchsuchen, dann `Content/Frontier` löschen und Editor neu starten. |
| Ruckelt | Im Editor *Settings → Engine Scalability Settings → High* oder *Medium*. |
| Projekt fragt nach der Engine-Version | Rechtsklick auf `.uproject` → *Switch Unreal Engine version* → 5.8. |
