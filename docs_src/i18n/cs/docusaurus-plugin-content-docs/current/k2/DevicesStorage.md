---
version: "2.13"
displayed_sidebar: tutorialSidebar
---
# Zařízení: Úložiště
![2.13](https://img.shields.io/badge/Version-2.13-blue)

:::info Katalog 2
Tato stránka je kopií dokumentace **Katalog 2** (2.13), uchovanou pro informaci. Pro Katalog 3 viz [aktuální dokumentaci](../Overview).
:::


## Souhrn
Tato stránka popisuje všechny funkce zobrazení **Seznam úložiště** na obrazovce [Zařízení](Devices).

Zařízení **Úložiště** představuje fyzický disk nebo jiné úložné médium, ze kterého lze vytvořit jeden nebo více katalogů.

Data přidružená k úložnému zařízení kombinují tři typy informací:
- *Fyzická*: **volné místo**, **využité místo**, **celkový prostor**, **popisek**, **systém souborů** — čteny z disku při připojení.
- *Vypočítaná*: **celkový počet souborů** a **celková velikost souborů** — automaticky odvozeny z katalogů přidružených k tomuto úložišti.
- *Definovaná uživatelem*: **cesta**, **typ**, **značka**, **model**, **sériové číslo**, **datum výroby**, **komentáře**.

Úložná zařízení mohou být umístěna pouze ve *Fyzické skupině* a jejích podpoložkách.

![Seznam úložiště zobrazující zařízení s využitím místa a počtem přidružených katalogů](/img/k2/devices_storage_01.png)

## Seznam a výběr
Seznam úložných zařízení lze zúžit pomocí panelu **[Výběr](Selection)** vlevo.

Pokud cesta úložného zařízení ukazuje na připojené a dostupné umístění, ikona je zobrazena barevně, což znamená, že úložiště je **aktivní**.

## Tlačítka akcí

| Tlačítko | Povoleno, když | Popis |
|----------|---------------|-------|
| *Aktualizovat* | Je vybráno úložné zařízení | Aktualizuje vybrané úložné zařízení a všechny jeho přidružené katalogy |

:::note
Tlačítko *Všechny aktivní* není dostupné v zobrazení Seznam úložiště — je povoleno pouze v zobrazení Seznam katalogů.
:::

## Kontextová nabídka {#storage-context-menu}

Kliknutím pravým tlačítkem na úložné zařízení se otevře kontextová nabídka:

![Kontextová nabídka úložného zařízení zobrazující dostupné akce](/img/k2/devices_storage_02_context.png)

| Akce | Podmínka | Popis |
|------|----------|-------|
| *Aktualizovat* | Vždy | Aktualizuje vybrané úložné zařízení a všechny katalogy pod ním |
| *Upravit* | Vždy | Otevře [panel úprav](#edit) pro změnu polí úložného zařízení |
| *Otevřít složku* | Cesta je nastavena | Otevře cestu úložiště ve správci souborů |
| *Filelight* | Pouze aktivní úložiště | Otevře [Filelight](https://apps.kde.org/filelight/) v cestě úložiště |
| *Zrušit přiřazení tohoto úložiště* | Úložiště je v podskupině | Odebere úložiště z nadřazeného virtuálního zařízení (úložiště samotné není smazáno) |
| *Smazat toto úložiště* | Vždy | Trvale odstraní úložné zařízení (možné pouze pokud k němu nejsou přidruženy žádné katalogy) |

## Upravit {#edit}

Panel úprav umožňuje změnit všechna pole úložného zařízení:

![Panel úprav úložného zařízení zobrazující všechna konfigurovatelná pole](/img/k2/devices_storage_03_edit.png)

| Pole | Popis |
|------|-------|
| *Název zařízení* | Zobrazovaný název úložného zařízení |
| *Zdrojová cesta* | Přípojný bod nebo kořenová cesta zařízení (např. `/media/uzivatel/MujDisk` na Linuxu, `E:\` na Windows) |
| *Typ* | Typ zařízení (např. interní disk, externí disk, USB, NAS…) |
| *Popisek* | Popisek souborového systému disku |
| *Systém souborů* | Typ souborového systému (např. ext4, NTFS, exFAT…) |
| *Značka* | Výrobce disku |
| *Model* | Název modelu disku |
| *Sériové číslo* | Sériové číslo disku |
| *Datum výroby* | Datum výroby disku |
| *Komentář 1 / 2 / 3* | Volná textová pole pro poznámky |
| *Obrázek* | Obrázek přidružený k tomuto úložišti — viz [Obrázek zařízení](#device-picture) níže |
| *Nadřazené zařízení* | Virtuální zařízení nebo skupina, do které toto úložiště patří |

### Změna zdrojové cesty {#storage-path-change}

Když je *Zdrojová cesta* změněna a uložena, Katalog detekuje změnu a nabídne tři možnosti pro aktualizaci všech přidružených indexů katalogů:

| Možnost | Popis |
|---------|-------|
| *Nahradit kořen cesty* | Okamžitě aktualizuje všechny indexované cesty souborů a složek v každém přidruženém katalogu nahrazením starého prefixu novým — bez nutnosti opětovného skenování, funguje bez připojeného zařízení |
| *Úplné přeskenování* | Znovu prohledá všechny katalogy pod tímto úložným zařízením z nové cesty |
| *Přeskočit* | Uloží novou cestu bez změny jakéhokoli indexu katalogu |

*Nahradit kořen cesty* je nejrychlejší možností, pokud se zařízení fyzicky nezměnilo a změnil se pouze jeho přípojný bod nebo písmeno jednotky.

## Obrázek zařízení {#device-picture}

K úložnému zařízení lze přiřadit obrázek pro snadnou vizuální identifikaci.

Postup:
1. Umístěte soubory obrázků do **složky obrázků** (konfigurovatelné v [Nastavení](Settings#images-folder), výchozí hodnota: `<složka_kolekce>/images`).
2. V panelu úprav úložiště vyberte požadovaný obrázek z rozevíracího seznamu *Obrázek* — zobrazuje všechny soubory obrázků nalezené ve složce obrázků.
3. Uložte úložiště pro použití přiřazení.

Pokud není obrázek explicitně přiřazen, Katalog jako záložní možnost hledá soubor pojmenovaný `<IDúložiště>.jpg` ve složce obrázků.

![Úložné zařízení s přidruženým obrázkem zobrazeným v panelu úprav](/img/k2/devices_storage_04_picture.png)

## Vývoj
Několik nápadů na rozvoj této obrazovky:
* Viz přehled [vývoje Zařízení](https://github.com/users/StephaneCouturier/projects/7/views/1?filterQuery=devices).
