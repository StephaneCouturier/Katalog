---
version: "3.1"
---
# Zařízení
![3.1](https://img.shields.io/badge/Version-3.1-blue)

## Shrnutí
Tato stránka popisuje stránku **Zařízení**, kde se zobrazují a spravují zařízení sbírky:
* [model zařízení](#model): katalogy, úložiště, virtuální zařízení a skupiny,
* [zobrazení](#views): všechna zařízení, úložiště nebo katalogy, jako tabulka, karty nebo galerie,
* [akce stránky](#page-actions): aktualizace všech aktivních katalogů, snímek, nová skupina nebo úložiště,
* [místní nabídka](#context-menu) zařízení: aktualizace, prozkoumání, úprava, kontrolní součty, rozdělení, přiřazení, archivace, smazání,
* [archivace](#archive) zařízení, které se už nepoužívá.

Úprava zařízení (název, cesta, možnosti katalogu, údaje o úložišti) je popsána na stránce [Úprava zařízení](DevicesEdit).

![Stránka Zařízení: všechna zařízení jako strom karet](/img/devices_01_overview.png)

## Model zařízení {#model}

### Definice
* **Katalog** je rejstřík souborů jedné složky: jeho **zdrojové cesty**. Katalogy se vytvářejí na stránce [Vytvořit](Create).
* **Úložné** zařízení je fyzický disk nebo jiné médium, na kterém jsou uloženy soubory. Má cestu, kde je připojeno, a fyzický prostor.
* **Virtuální** zařízení seskupuje jiná zařízení. Nemá vlastní data a sčítá údaje zařízení pod sebou.
* **Skupina** je virtuální zařízení na vrcholu stromu:
    * **Fyzická skupina** je jediná a vyhrazená pro fyzická zařízení (počítač, disk, telefon…) a jejich katalogy,
    * každá jiná je **Virtuální skupina**, ke které se přiřazují existující katalogy, například všechny katalogy fotografií do skupiny *Photos*.

Každé zařízení může mít **komentář**: volnou poznámku zobrazenou u jeho názvu.

### Hierarchie

![Hierarchie zařízení: skupiny, virtuální zařízení, úložná zařízení a katalogy](/img/devices_model.png)

Katalog patří k jednomu úložišti ve Fyzické skupině. Může být také přiřazen k virtuálním zařízením Virtuálních skupin: to umožňuje vyhledávat pouze v těchto katalozích a vidět jejich součty.

### Dostupná zařízení {#available}
Zařízení je **dostupné**, když je jeho cesta dosažitelná: disk je připojen a namountován. Jeho ikona je barevná; nedostupné zařízení má šedou ikonu.<br/>
V katalozích nedostupných zařízení lze stále vyhledávat a prozkoumávat je; zařízení potřebují pouze akce, které čtou disk (aktualizace, otevření, kontrolní součty…).

## Zobrazení {#views}
Lišta v horní části stránky volí, co se zobrazuje a jak.

| Tlačítko | Účinek |
|----------|--------|
| *Všechna zařízení* | Celý strom: Fyzická skupina s úložišti a katalogy a Virtuální skupiny s přiřazenými zařízeními. |
| *Úložiště* | Pouze úložná zařízení. |
| *Katalogy* | Pouze katalogy. |
| *Tabulka* | Každé zařízení je řádek, s jedním sloupcem pro každou hodnotu. |
| *Karty* | Každé zařízení je karta s názvem, komentářem, údaji a nabídkou akcí. |
| *Galerie* | Každé zařízení je karta s velkým obrázkem nahoře a údaji pod ním. Viz [Galerie](#gallery). |
| *Celá tabulka* | V tabulce zobrazí všechny sloupce, včetně interních ID a méně používaných údajů. |
| *Filtrovat z výběru* | Zobrazí pouze zařízení vybrané na stránce [Výběr](Selection) a zařízení pod ním. |

Volby se ukládají pro každou sbírku. Výchozí zobrazení je *Karty*.

### Součty
Se zobrazením *Úložiště* nebo *Katalogy* ukazuje lišta pod tlačítky součty zobrazených zařízení:
* *Katalogy*: počet katalogů, *Celková velikost souboru*, *Celkový počet souborů*,
* *Úložiště*: počet zařízení, *Celkové místo*, místo *Použitý* a *Volný*.

[Archivovaná](#archive) zařízení se nikdy nezapočítávají, ani když jsou zobrazena.

### Tabulka
* **Kliknutím na nadpis sloupce** seřadíte podle tohoto sloupce; dalším kliknutím pořadí obrátíte. Čísla, velikosti a data se řadí podle hodnoty.
* **Přetažením** čáry mezi dvěma nadpisy sloupců změníte šířku sloupce; **dvojitým kliknutím** na ni přizpůsobíte sloupec obsahu. Šířky sloupců *Název* a *Cesta* se zachovají, pro každé zobrazení zvlášť.
* Ve zobrazení *Všechna zařízení* šipka před názvem sbalí nebo rozbalí zařízení pod ním.
* **Kliknutím pravým tlačítkem** na řádek (nebo dlouhým stiskem) otevřete stejnou [místní nabídku](#context-menu) jako na kartě.
* Klávesnice funguje jako ve [výsledcích vyhledávání](SearchResults#keyboard). Ve zobrazení *Všechna zařízení* `←` a `→` také sbalují a rozbalují vybraný řádek.

Hlavní sloupce:

| Zobrazení | Sloupce |
|-----------|---------|
| *Všechna zařízení* | *Název*, *Počet souborů*, *Celková velikost*, *Použité místo*, *Volný prostor*, *Celkový prostor*, *Datum aktualizováno*, *Cesta*. |
| *Úložiště* | *Název*, *ID úložiště*, *Počet souborů*, *Celková velikost*, *Použité místo*, *Volný prostor*, *Celkový prostor*, *Datum aktualizováno*, *Cesta*, *Popisek*, *Souborový systém*. |
| *Katalogy* | *Název*, *Počet souborů*, *Celková velikost*, *Datum aktualizováno*, *Cesta*, *Typ souboru*, *Skrytý*, *Metadata*, *Kontrolní součet*, *Rodičovské úložiště*. |

*Celá tabulka* přidává podle zobrazení: *Typ zařízení*, *Aktivní*, ID, *Typ*, *Značka*, *Model*, *Sériové číslo*, *Datum výroby*, *Komentář 1* až *Komentář 3*, *Verze aplikace* a v režimu Paměť *Datum načtení* a *Cesta k souboru*.

![Stránka Zařízení: seznam úložišť jako tabulka s lištou součtů](/img/devices_02_table.png)

### Karty {#cards}
Karta ukazuje ikonu a název zařízení, jeho komentář a řádek s typem, počtem souborů a velikostí, u úložiště využitým, volným a celkovým místem a datem poslední aktualizace.<br/>
Úložiště, které má [obrázek](DevicesEdit#picture), ho také ukazuje, zmenšený, vpravo na kartě: kliknutím ho otevřete v plné velikosti.<br/>
Ve zobrazení *Všechna zařízení* jsou karty odsazené podle stromu a šipka vpravo na kartě sbalí nebo rozbalí zařízení pod ní.<br/>
Tlačítko nabídky vpravo na kartě, kliknutí pravým tlačítkem nebo dlouhý stisk otevře [místní nabídku](#context-menu).

![Stránka Zařízení: úložná zařízení jako karty se zmenšenými obrázky](/img/devices_03_cards.png)

### Galerie {#gallery}
Galerie je mřížka stejně širokých karet s tolika sloupci, kolik se jich vejde do okna.
* **Obrázek**: zobrazí se velký v horní části karty. Kliknutím ho otevřete v plné velikosti.
* **Bez obrázku**: katalogy, virtuální zařízení a úložiště bez obrázku místo něj zobrazují velkou ikonu svého typu.
* **Text**: název, komentář a stejné údaje jako v zobrazení *Karty* jsou pod obrázkem.
* **Akce**: tlačítko nabídky na kartě, kliknutí pravým tlačítkem nebo dlouhý stisk otevře stejnou [místní nabídku](#context-menu) jako v zobrazení *Karty*.
* **Pořadí**: v zobrazení *Všechna zařízení* karty dodržují pořadí stromu, bez odsazení. Zobrazí se všechna zařízení, i ta sbalená v zobrazení *Karty* nebo *Tabulka*.

![Stránka Zařízení: úložná zařízení v galerii s obrázky](/img/devices_04_gallery.png)

Přidání obrázku k úložnému zařízení popisuje stránka [Úprava zařízení](DevicesEdit#picture).

## Akce stránky {#page-actions}

| Akce | Popis |
|------|-------|
| *Všechny aktivní* | Aktualizuje všechny **dostupné** katalogy pod zařízením vybraným na stránce [Výběr](Selection) (celou sbírku, když je vybráno *Všechno*). Nejprve se zobrazí otázka, zda zobrazit shrnutí pro každý katalog (*Ano*), pouze celkový výsledek (*Ne*), nebo akci zrušit. |
| *Zastavit* | Zastaví probíhající aktualizaci. |
| *Snímek* | Zaznamená aktuální údaje celé sbírky (soubory a velikost katalogů, volné a celkové místo úložišť) pro [Statistiku](Statistics). Shrnutí ukáže nové součty a co se změnilo od předchozího snímku. |
| *Vložit virtuální skupinu* | Vytvoří novou Virtuální skupinu a otevře ji v [Úpravě zařízení](DevicesEdit). |
| *Přidat úložiště* | Vytvoří nové úložné zařízení ve Fyzické skupině a otevře ho v [Úpravě zařízení](DevicesEdit). |
| *Zavřít* | Zavře stránku (také `Esc`). |

Aktualizace vyžádané během jiné probíhající aktualizace se neztratí: čekají ve frontě zobrazené v panelu činnosti (viz [Rozhraní](Interface)).

## Místní nabídka {#context-menu}

![Místní nabídka karty katalogu](/img/devices_03_context_menu.png)

Nabídka začíná názvem zařízení. Její položky závisí na typu zařízení:

| Položka | Pro | Akce |
|---------|-----|------|
| *Vyhledávání* | Všechna | Vybere zařízení a otevře stránku [Vyhledávání](Search). |
| *Aktualizovat* | Úložiště, Virtuální, dostupný Katalog | Znovu načte soubory ze zařízení a aktualizuje katalog. U úložného nebo virtuálního zařízení aktualizuje všechny katalogy pod ním. |
| *Prozkoumat* | Katalog | Otevře katalog na stránce [Prozkoumat](Explore). |
| *Upravit* | Všechna | Otevře zařízení v [Úpravě zařízení](DevicesEdit). |
| *Duplikovat* | Katalog nebo úložiště ve Fyzické skupině | Vytvoří kopii s názvem `<název> (2)` bez nového načítání zařízení. Katalog se zkopíruje i se svými soubory; úložné zařízení se zkopíruje bez svých katalogů a dostane nové ID úložiště. |
| *Otevřít složku* | Zařízení s cestou | Otevře cestu ve správci souborů. |
| *Filelight* | Dostupné Úložiště a Katalog | Otevře [Filelight](https://apps.kde.org/filelight/) na cestě, aby bylo vidět, co zabírá místo. Vyžaduje nainstalovaný Filelight. |
| *Ověřit kontrolní součty* | Katalog | Po potvrzení znovu vypočítá kontrolní součty všech souborů a porovná je s uloženými. Zpráva uvede celkový počet souborů a počet ověřených, neshodných a chybějících. |
| *Ověřit typy MIME* | Dostupný Katalog | Přečte obsah každého dosud neověřeného souboru, zjistí jeho skutečný typ a opraví typ odhadnutý při indexaci podle přípony. Když se typ od přípony liší, zpráva uvede počet neshod a cestu ke zprávě uložené ve složce sbírky (v režimu *Hostováno* v domovské složce), s tlačítkem *Otevřít zprávu*. Není dostupné během jiné operace se zařízením nebo během vyhledávání. |
| *Rozdělit katalog podle podsložky* | Katalog | Viz [Rozdělení katalogu](#split). |
| *Rozdělit katalog podle typu souboru* | Katalog | Viz [Rozdělení katalogu](#split). |
| *Přidat virtuální zařízení* | Virtuální | Vytvoří pod tímto zařízením virtuální zařízení a otevře ho v [Úpravě zařízení](DevicesEdit). |
| *Přidat úložné zařízení* | Virtuální, ve Fyzické skupině | Vytvoří pod tímto zařízením úložné zařízení a otevře ho v [Úpravě zařízení](DevicesEdit). |
| *Přiřadit vybraný katalog* | Virtuální, ve Virtuální skupině | Přiřadí tomuto virtuálnímu zařízení katalog vybraný na stránce [Výběr](Selection). Dostupné, když je vybrán katalog. |
| *Zrušit přiřazení tohoto katalogu*, *Zrušit přiřazení tohoto úložiště* | Katalog nebo úložiště ve Virtuální skupině, kromě katalogů vytvořených Katalogem (výsledky vyhledávání, Záloha výsledků, Archiv výsledků) | Po potvrzení odebere zařízení z tohoto virtuálního zařízení. Samotné zařízení se zachová. |
| *Archivovat*, nebo *Obnovit*, když je archivováno | Všechna kromě *Fyzické skupiny* a *Výsledků vyhledávání* | Vyřadí zařízení z aktuální sbírky, nebo ho do ní vrátí. Viz [Archivace zařízení](#archive). |
| *Smazat tento katalog*, *Smazat toto úložiště*, *Smazat* | Všechna ostatní | Po potvrzení smaže zařízení ze sbírky. Zařízení, pod kterým jsou ještě jiná zařízení, i archivovaná, smazat nelze. Odkazy [Zálohy](BackUp), které zařízení používají, se smažou s ním; potvrzení uvádí jejich počet. Soubory na disku zůstanou nedotčeny. |

### Rozdělení katalogu {#split}
Katalog lze nahradit několika menšími katalogy. Původní katalog se odstraní: **tuto akci nelze vrátit zpět.**

* *Rozdělit katalog podle podsložky*: vytvoří jeden katalog pro každou podsložku přímo pod zdrojovou cestou, pojmenovaný `<název katalogu>_<podsložka>`, a jeden pojmenovaný `<název katalogu>_(root)` pro soubory přímo ve zdrojové cestě. Nejprve se vyžádá potvrzení.
* *Rozdělit katalog podle typu souboru*: vytvoří jeden katalog pro každý nalezený typ souboru (Zvuk, Obraz, Text, Video, Jiné) na stejné zdrojové cestě. Dialog nabízí:
    * *Ověřit a rozdělit*: nejprve spustí *Ověřit typy MIME* pro přesný výsledek, pak rozdělí. Dostupné, když je zařízení dostupné.
    * *Rozdělit bez ověření*: použije typy souborů již uložené v katalogu.

## Archivace zařízení {#archive}
Archivujte zařízení, které je nefunkční, prodané nebo nahrazené: Katalog si o něm ponechá záznam, ale vyřadí ho z aktuální sbírky. Soubory na disku zůstanou nedotčeny a nic se neztratí: indexované soubory, značky i statistika se zachovají.

* **Archivace**: *Archivovat* v místní nabídce katalogu, úložiště nebo virtuálního zařízení, na této stránce nebo na stránce [Výběr](Selection#context-menu).
* **Potvrzení**: zobrazí se pouze tehdy, když zařízení používají odkazy [Zálohy](BackUp), a uvádí počet odkazů, které budou skryty.
* **Zobrazení archivovaných zařízení**: ve výchozím stavu jsou skrytá. Zaškrtněte *Zobrazit archivovaná* v [možnostech zobrazení](Selection#display-options) stránky Výběr a zobrazí se ztlumeně na obou stránkách.
* **Obnovení**: *Obnovit* ve stejné nabídce vrátí zařízení do aktuální sbírky bez nového prohledávání.
* **Všechna jeho místa**: zařízení přiřazené k virtuálním zařízením se archivuje nebo obnoví všude najednou.

### Co lze archivovat nebo obnovit {#archive-order}

| Zařízení | *Archivovat* | *Obnovit* |
|----------|--------------|-----------|
| Katalog | Vždy | Když není archivováno jeho úložiště ani žádné virtuální zařízení, ke kterému je přiřazen |
| Úložiště, Virtuální | Když je prázdné nebo když je vše pod ním již archivováno | Když zařízení nad ním není archivováno. Zařízení pod ním zůstanou archivovaná: obnovte je jedno po druhém. |

*Archivovat* a *Obnovit* nejsou dostupné, když tomu tak není, a během jiné operace (aktualizace, vyhledávání, záloha…).

### Co se u archivovaného zařízení změní {#archive-effects}

| Oblast | Účinek |
|--------|--------|
| [Vyhledávání](Search) | Přeskočí se, pokud není vybráno samotné archivované zařízení. |
| [Prozkoumat](Explore) | Archivovaný katalog lze stále otevřít, a když je disk připojen, i jeho soubory. |
| Aktualizace | Přeskočí se při všech aktualizacích, včetně *Všechny aktivní*. |
| Změny | Pouze pro čtení: dokud se neobnoví, nelze ho upravit, duplikovat, ověřit, rozdělit ani přiřadit. Smazat ho lze. |
| Součty | Jeho soubory, velikost a místo se už nezapočítávají do zařízení nad ním. |
| [Statistika](Statistics) | Jeho dřívější záznamy se zachovají a žádné nové se nepřidávají. |
| [Záloha](BackUp) | Odkazy, které ho používají, jsou skryté a nespouštějí se. Po obnovení zařízení se vrátí beze změny. |
| Seznamy zařízení | Nenabízí se pro nový katalog, nadřazené zařízení, odkaz zálohy ani porovnání ve Vyhledávání. |

:::note
* **Není to odkaz zálohy**: *Archiv katalogu* a *Archiv výsledků* jsou [typy odkazů](BackUp#type), které **přesouvají soubory**. Archivace zařízení nic nepřesouvá.
* **Starší verze**: Katalog 3.1 a starší archivovaný stav ignorují a s těmito zařízeními zacházejí jako s aktuálními. V režimu *Paměť* se stav ztratí, když zařízení uloží.
:::

## Vývoj
* Viz backlog [vývoje Zařízení](https://github.com/users/StephaneCouturier/projects/7/views/1?filterQuery=devices).
