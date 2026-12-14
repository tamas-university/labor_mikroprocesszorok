# megvalósított feladat
Az elvégzett feladat az volt, hogy egy fényérzékelő által mért értéket a program le kellett olvasson és ezt kijelezze egy időbélyeggel. A kijelzőn, az utolsó időbélyeg mellett az időt is kijelzi a mikrovezérlő.
+ a fényérzékelő, a mikrokontrollerbe beépített fényérzékelő
+ az időméréshez a mikrovezérlőbe beépített RTC modult alkalmaztam.
	+ ezt a modult egy külső oszcillátorra kötöm, akkor is tud számolni, ha nem kap a mikrovezérlő áramot. 
+ a kijelző a labor gyakorlatok során alkalmazott OLED kijelző. 

## funkcionális követelmények
+ a projekt képes kell legyen az RTC által biztosított precizitást kihasználni. 
+ a projekt egy időbélyeget kell egyszerre megtartson, a mért fényértékkel
+ a fényértéket a program abszolút értékben kell kijelölje. (a sensor-ról leolvasott érték)

## nem-funkcionális követelmények
+ az elkészített program az `STM32F405VGT6` microcontrolleren kell működjön, a laboron használt custom fejlesztői lapon.
+ a képernyőn kívül, a fejlesztői lapon levő alkatrészeket kell felhasználja a projekt. 
+ a program C nyelvben kell legyen íródva. Ezt cross-compilation-el kell fordítani a microcontroller ARM core-jára.
+ a program a mikrovezérlő vezérlését a HAL (Hardware Abstraction Layer) függvények segítségével végzi. 

# modulok közti kommunikáció
+ a projektben azokkal a modulokkal amelyek a mikrokontroller-nek bemeneti adatot adnak a mikrovezérlő polling módszerrel kommunikál
	+ RTC -> a beépített RTC-t a memóriáján keresztül éri el a microvezérlő, a HAL függvények segítségével. 
	+ fény szenzor -> ezzel a modullal I2C protokolon keresztül kommunikál. 
+ a projektben alkalmazott OLED kijelző, kimeneti perifériaként van alkalmazva. 
	+ Ezt a perifériát is, a mikrovezérlő, I2C protokolon keresztül vezérli.
		+ először a kiírandó értéket a mikrovezérlő a memóriájába írja, majd ez az érték kikerül a képernyőre.  
	+ Ezt a perifériát rá kell kötni a fejlesztői lapra. 

# modulok alkalmazása
## fény szenzor
+ a program indulásakor állítódik be. Egy jelet kap, hogy elinduljon, innen ez önmagától végzi a mérést. 
	+ egy mérés ~402 ms-ba tellik, a program 450 ms-onként olvassa le az értékét a szenzornak. 
+ az indítása után 450 ms-onként a program leolvassa a mért értéket polling módszerrel. 
+ a fényszenzort blockoló módban olvassa a program, ha az olvasás alatt hiba történik, akkor a kontrolleren levő ledek elkezdenek pislogni. 

## RTC
+ a program induláskor ezt is beállítja. (ez a modul 01.01.2000 00:00:00 időponttól kezdi el mérni az időt)
	+ a beállításkor ellenőrzi a program, hogy be van-e írva egy érték egyik regiszterébe az RTC-nek, ha igen, akkor nem állítja újra. (ezzel az értékkel van jelezve, hogy egyszer már be volt állítva az RTC modul és méri azóta az időt)
+ az RTC modul a kontrollertől függetlenül számol, csak a leolvasása van polling módszerrel
	+ az időbélyegen kívül, az éppen mért időnek a kiírására, minden másodpercben leolvassa a program az RTC értékét. 
+ mikor két olvasás között a mért fényérték 50 egységet változott, akkor:
	+ a program leolvassa az RTC értékét abban az időpillanatban
	+ kiírja a kijelzőre a fényértéket és az RTC-ből kiolvasott értéket. 

## OLED kijelző
+ a program indulásakor vár 100 ms-ot, hogy beinduljon a kijelző, majd beállítsa ezt a perifériát is:
	+ memória címzéses vezérlés beállítása
	+ a képernyő orientációja (vízszíntes)
	+ kontraszt (maximális érték)
+ az OLED kijelzőnél alkalmazva van egy buffer is. 

```
a projekt megvalósítása során felhasználtam a labor órákon elkészített projekteket és példaprojekteket. 
```