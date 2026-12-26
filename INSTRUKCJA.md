# Cider 1.3.0 — instrukcja obsługi

Cider to przester high gain do gitary z bramką szumów. Brzmienie dopasowano do pomiarów sprzętowego pedału overdrive.

## Instalacja

1. Rozpakuj `release/Cider_1.3.0_MPC.zip` i skopiuj folder `Ml Dean - VST - Cider` do `VST2 Plugins` na dysku MPC.
2. W Preferences → Enhancements włącz **Enable Enhancements** i **External Plugin Support**.
3. Zrestartuj MPC.
4. Dodaj Cider w slocie **Insert**, z grupy **External Plugins**.

Przed testowaniem zapisz projekt.

## Droga sygnału

```
Gitara → Input → przester (z Tone) → Gate i Volume → symulacja kolumny (osobna wtyczka)
```

Cider nie ma w sobie symulacji kolumny. Dodaj ją za nim albo graj przez prawdziwy wzmacniacz.

## Kontrolki

| Kontrolka | Zakres | Domyślnie | Co robi |
| --- | --- | --- | --- |
| Volume | 0 do 10 | 5 | Głośność wyjściowa; 0 to cisza |
| Tone | 0 do 10 | 6 | Od ciemnego do jasnego |
| Gate | 0 do 10 | 3,5 | 0 wyłącza; wyżej mocniej wycisza szum między dźwiękami |
| Gain | 0 do 10 | 7 | Ilość przesteru |
| Input | -24 do +24 dB | 0 dB | Dopasowanie poziomu przed przesterem |
| Blend | 0 do 100% | 100% | Miks z czystym sygnałem: 0 to sama nieprzetworzona gitara, 100 to sam Cider. Volume, Gate i Input nie zmieniają czystego toru |

**Q-Linki:** Gain, Tone, Volume. Z Shift: Gate, Input, Blend.

## Ustawienia na start

- **Ustawienia domyślne:** Gain 7, Tone 6, Gate 3,5.
- **Mniej brudu:** Gain 5.
- **Ściana przesteru:** Gain 9, w razie potrzeby Gate wyżej.

## Gdy coś nie gra

- **Za mało przesteru:** podnieś Input, potem Gain.
- **Bramka ucina wybrzmienia:** zmniejsz Gate.
- **Szumi w pauzach:** zwiększ Gate.
- **Brzęczy i kłuje w uszy:** brakuje symulacji kolumny; można też skręcić Tone.
