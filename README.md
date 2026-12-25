# Project Frontier

Aufbauspiel in der Ich-Perspektive: Wald erkunden, Material sammeln, Bäume fällen, ein Dorf bauen und Bewohner versorgen.

| Ordner | Inhalt |
|---|---|
| `docs/` | Browser-Version, sofort spielbar (three.js, kein Build-Schritt) |
| `unreal/` | Projekt für Unreal Engine 5.8, Anleitung in `unreal/README.md` |

## Im Browser spielbar machen (GitHub Pages)

1. Im Repository **Settings → Pages** öffnen.
2. Bei *Source* **Deploy from a branch** wählen, Branch `main`, Ordner **/docs**, dann **Save**.
3. Nach ein bis zwei Minuten läuft das Spiel unter `https://<dein-name>.github.io/<repository>/`.

Mit einem kostenlosen GitHub-Konto muss das Repository dafür öffentlich sein.

## Auf dem eigenen PC testen

Im Ordner `docs` den Befehl `python -m http.server` starten und `http://localhost:8000` öffnen. Ein Doppelklick auf `index.html` reicht nicht, weil der Browser die Dateien dann nicht laden darf.

## Steuerung

WASD laufen, Maus umsehen, Umschalt rennen, Leertaste springen, E sammeln und benutzen, linke Maustaste schlagen und bauen, I Inventar, B bauen, V zurückbauen, T Dorf, M Karte, U Updates, ESC Pause.

## Aufbau der Browser-Version

| Datei | Aufgabe |
|---|---|
| `rules.js` | Gegenstände, Rezepte, Bauteile, Ziele |
| `logic.js` | Inventar, Gelände, Bauregeln |
| `game.js` | Spieler, Fällen, Bauen, Nachwachsen, Spielstand |
| `village.js` | Bewohner und ihre Aufgaben |
| `map.js` | Karte |
| `weather.js` | Regen, Nebel, Funken, Glühwürmchen |
| `animals.js` | Rehe und Hasen |
| `post.js` | Bildeffekte: Sonnenstrahlen, Dunst, Schatten, Leuchten |
| `updates.js` | Liste im Fenster „Updates“ |
| `world.js` | Grafik, Wald, Himmel |
| `ui.js`, `style.css` | Anzeige und Menüs |

Der Spielstand liegt im Browser des Spielers (`localStorage`).

## Spielstand auf mehreren Geräten (Name und Passwort)

Braucht einen Firestore-Speicher bei Firebase. Regeln aus `firestore.rules` dort einfügen und die Projekt-ID in `docs/config.js` eintragen. Solange sie leer ist, bleibt die Anmeldung ausgeblendet. Name und Passwort verlassen das Gerät nie, gespeichert wird nur verschlüsselter Text.
