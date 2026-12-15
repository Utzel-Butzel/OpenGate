# USB Power Switch für OpenGate

Mit diesem Umbau schaltet der ESP32-S3 eine kleine LED-Leuchte über WLAN. Die Buchse **COM** versorgt das Board. An **USB** liegt die geschaltete Spannung an. Die beiden Lötpads **USB-OTG** müssen voneinander getrennt bleiben.

> **Prototyp, noch nicht am Gerät geprüft.** Die Anleitung setzt die Beschaltung des [YD-ESP32-S3 V1.4](https://mischianti.org/wp-content/uploads/2023/08/YD-ESP32-S3-SCH-V1.4.pdf) voraus. Die Aufschrift N16R8 allein identifiziert die Platine nicht. Prüfe die Pads vor dem Löten mit einem Multimeter.

Die Buchse USB hat weiterhin die Widerstände eines USB-C-Eingangs. Sie handelt weder Strom noch Spannung aus. Kennzeichne die Buchse und verwende sie ausschließlich für eine zugeordnete, passive Zweidrahtlast. Schließe dort niemals einen PC, ein Netzteil, eine Powerbank oder ein Gerät mit eigener Versorgung an. Über die Diode D2 kann auch bei ausgeschaltetem Ausgang Strom zurück ins Board fließen.

## Material

- YD-ESP32-S3 mit zwei USB-C-Buchsen und rückseitigem USB-OTG-Jumper
- [TI TPS2051BDBVR](https://www.ti.com/lit/ds/symlink/tps2051b.pdf) mit nummerierter SOT-23-5-Adapterplatine
- Drei Widerstände mit 10 kΩ, zwei Keramikkondensatoren mit 100 nF, kurze isolierte Litzen und Isoliermaterial
- USB-C-Stecker auf Lötpads ohne eigene Elektronik, rote LED und 1 kΩ Vorwiderstand für den Test
- Multimeter, strombegrenzte 5-V-Versorgung, Lötkolben und Entlötlitze

## Lötpads identifizieren

1. Ziehe alle Kabel ab. Entferne eine vorhandene **USB-OTG**-Brücke mit Entlötlitze. Lass **IN-OUT** und **RGB** unverändert.
2. Stecke den spannungslosen Messadapter in **USB**. Das Pad mit direktem Durchgang zu VBUS ist **B**. Das andere Pad **A** muss mit der Kathode von D2 an der internen Versorgung verbunden sein. Die Diode kann in einer Richtung leiten. Bei einem Kurzschluss zwischen den Pads in beiden Richtungen oder abweichender Schaltung brich ab.
3. Schließe bei abgezogenen Kabeln 10 kΩ von B nach GND an und befestige die isolierten Messleitungen. Versorge das Board nur über COM. Miss Gleichspannung gegen GND. An A erwartest du knapp 5 V, an B ungefähr 0 V. Bei abweichenden Werten nicht weiterbauen. Trenne zum Löten wieder alle Kabel.

## Lastschalter einbauen

Orientiere Pin 1 anhand der Draufsicht im [TI-Datenblatt, Tabelle 5-1](https://www.ti.com/lit/ds/symlink/tps2051b.pdf#page=4). Die Nummerierung gilt nur für die fünfpolige SOT-23-Version des TPS2051B.

| Pin | Verbindung | Zusätzlich |
| --- | --- | --- |
| 1 OUT | Pad B zur USB-Buchse | 100 nF nach GND. Die 10 kΩ aus dem Messtest bleiben angeschlossen. |
| 2 GND | GND des ESP32 | Gemeinsame Masse |
| 3 OC | GPIO5 | 10 kΩ nach 3V3 für die Fehlermeldung |
| 4 EN | GPIO4 | 10 kΩ nach GND hält den Ausgang beim Start aus |
| 5 IN | Pad A zur Platinenversorgung | 100 nF nach GND |

Setze die Kondensatoren direkt an den Chip. Isoliere und fixiere den Adapter. Prüfe die Anschlüsse auf Kurzschlüsse. Niemals 5 V an einen GPIO legen. Die LED erhält ihren Strom ausschließlich vom geschalteten Ausgang.

## Inbetriebnahme

1. Lass USB frei. Installiere **USB Power Switch** über COM. Die Installation ersetzt das bisherige Gate. Verbinde das Board über **Set up Wi-Fi** mit einem vertrauten 2,4-GHz-WLAN und öffne die angezeigte Adresse. Jeder im selben Netz kann schalten.
2. Miss die Spannung am leeren USB-Ausgang mit dem Messadapter. Nach dem Start und bei **Turn off** muss sie nahe 0 V liegen. Bei **Turn on** sollte sie etwa dem Messwert an A entsprechen. Prüfe auch das Verhalten beim Reset. Bei dauerhaft anliegender Spannung sofort die Versorgung trennen und die Brücke prüfen.
3. Ziehe alle Kabel ab. Verbinde VBUS am Stecker über 1 kΩ mit der Anode der roten LED und die Kathode mit GND. Lass Daten- und CC-Leitungen frei. Isoliere die Lötstellen. Stecke die LED in USB und versorge COM wieder mit 5 V. Prüfe beide Schaltzustände unter Last.
4. Bei erkanntem WLAN-Verlust schaltet das Gate ab. Nach der Wiederverbindung bleibt der Ausgang aus. Bei **Fault** zuerst die Stromversorgung trennen und die Schaltung prüfen. Nach Beseitigung der Ursache quittiert **Turn off** den Fehler, sofern OC wieder High meldet.

Bleibe bei diesem Versuchsaufbau unter 100 mA und prüfe die Spannung unter Last. Dieser vorläufige Zielwert ist keine geprüfte Belastbarkeitsangabe. Der Lastschalter begrenzt erst bei deutlich höherem Strom. Die Webseite zeigt das Steuersignal und die Fehlermeldung an. Für die tatsächliche Spannung brauchst du das Multimeter.
