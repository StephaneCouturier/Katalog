---
version: "3.1"
---
# Výsledky vyhledávání
![3.1](https://img.shields.io/badge/Version-3.1-blue)

## Shrnutí
Tato stránka popisuje stránku **Výsledky**, která se otevře vpravo od stránky [Vyhledávání](Search) při spuštění vyhledávání:
* [shrnutí](#summary-line) toho, co bylo nalezeno,
* [seznam výsledků](#results-list), řazený a procházený myší nebo klávesnicí,
* [výběr](#select-results) části výsledků,
* [filtry](#filters), které zúží seznam bez nového vyhledávání,
* [místní nabídka](#file-context-menu) souboru,
* [akce s výsledky](#batch-process), všemi nebo vybranými: export, kopírování, přesun, otevření v aplikaci, kontrolní součty, metadata, koš a smazání.

![Stránka Výsledky: řádek shrnutí, seznam nalezených souborů, filtry dole](/img/searchresults_01_overview.png)

## Řádek shrnutí {#summary-line}
Horní část stránky ukazuje:
* prohledané zařízení (například *Fyzická skupina / Photo Drive*),
* počet výsledků: nalezené soubory, složky, duplicity nebo rozdíly,
* celkovou velikost nalezených souborů, jejich nejmenší a největší velikost a rozmezí jejich dat.

Když zařízení souboru není dostupné (odpojené nebo se změnila jeho cesta), otevření souboru nebo jeho složky se odmítne a v dolní části okna se krátce zobrazí zpráva: *Zařízení není aktivní. Může být odpojeno nebo se změnila jeho cesta.*

Když je zařízení dostupné, ale soubor nebo složka už neexistuje (například když je potřeba katalog aktualizovat), otevření se také odmítne a zpráva zní *Soubor nebyl nalezen nebo jej nelze přečíst* nebo *Složka nebyla nalezena.*

## Seznam výsledků {#results-list}

### Sloupce
| Sloupec | Obsah |
|---------|-------|
| *Název* | Název souboru s ikonou jeho typu. |
| *Velikost* | Velikost souboru. |
| *Datum* | Datum poslední změny. |
| *Složka* | Složka souboru. |
| *Název katalogu* | Katalog, do kterého soubor patří. |
| *Typ souboru*, *Typ MIME* | Typ souboru. |
| *Šířka*, *Výška* | Rozměry, u obrázků a videí. |
| *Délka* | Délka, u zvukových a video souborů. |
| *Umělec*, *Album*, *Název* | U zvukových souborů. |
| *Kontrolní součet (SHA256)*, *Datum kontrolního součtu* | Kontrolní součet souboru a datum jeho výpočtu. |

Sloupce metadat a kontrolního součtu jsou vyplněny pouze u katalogů vytvořených s těmito volbami (viz [Vytvořit](Create)).<br/>
Když vyhledávání zobrazuje **pouze složky** (viz [Kritéria složky](Search#folder-criteria)), sloupce *Název*, *Velikost* a *Datum* se nezobrazují a každý řádek je složka.

### Práce se seznamem
* **Kliknutím** na řádek otevřete soubor ve výchozí aplikaci.
* **Kliknutím pravým tlačítkem** na řádek (nebo dlouhým stiskem) otevřete jeho [místní nabídku](#file-context-menu).
* **Kliknutím na nadpis sloupce** seřadíte podle tohoto sloupce; dalším kliknutím pořadí obrátíte. Řazení se zachová pro další vyhledávání.
* **Přetažením** čáry mezi dvěma nadpisy sloupců změníte šířku sloupce; **dvojitým kliknutím** na ni přizpůsobíte sloupec obsahu. Šířky sloupců *Název*, *Složka* a *Název katalogu* se zachovají.

### Výběr výsledků {#select-results}
*Vybrat* v horní části stránky zapíná a vypíná režim výběru. Použijte ho, chcete-li spustit [akci](#batch-process) jen u části výsledků.

| V tomto režimu | Účinek |
|----------------|--------|
| **Kliknutí** na řádek nebo `Enter` | Zaškrtne nebo odškrtne řádek, místo aby otevřelo soubor. |
| **Kliknutí pravým tlačítkem** na řádek | Otevře [místní nabídku](#file-context-menu) jako obvykle, například pro otevření souboru. |
| *Všechno* | Zaškrtne všechny řádky zobrazené podle [filtrů](#filters), navíc k již zaškrtnutým. |
| *Žádné* | Odškrtne vše, včetně řádků skrytých filtrem. |

* **Počet vybraných výsledků:** zobrazen pod řádkem shrnutí, spolu s *Všechno* a *Žádné*.
* **Přerušení a pokračování:** vypněte *Vybrat*, chcete-li otevírat soubory kliknutím, a pak ho znovu zapněte a pokračujte. Zaškrtnuté výsledky se zachovají; *Žádné* zůstává dostupné, *Všechno* se zobrazuje pouze v tomto režimu.
* **Co výběr zachová:** řazení, filtrování a spuštění akce. Vypadnou z něj jen [soubory, které po akci zmizely](#files-gone).
* **Co výběr zruší:** *Žádné* nebo nové vyhledávání, které také vypne režim.

### Klávesnice {#keyboard}
Po vyhledávání nebo po kliknutí na řádek lze seznam ovládat klávesnicí. Po vyhledávání ještě není vybrán žádný řádek: `↓` vybere první.

| Klávesa | Akce |
|---------|------|
| `↑` `↓` | Předchozí nebo další řádek. |
| `Page Up` `Page Down` | O stránku nahoru nebo dolů. |
| `Home` `End` | První nebo poslední řádek. |
| `Enter` | Otevře soubor, stejně jako kliknutí. V [režimu výběru](#select-results) zaškrtne nebo odškrtne řádek. |
| `Menu` nebo `Shift+F10` | Otevře místní nabídku řádku. |
| `Ctrl+E` (`Cmd+E` na macOS) | *Prozkoumat složku* řádku. |
| `←` `→` | Posune seznam vodorovně. |
| Psaní písmen | Přejde na další řádek, jehož název začíná napsaným textem. |

## Filtry {#filters}

![Filtry dole na stránce Výsledky: rychlý filtr a seznam katalogů](/img/searchresults_02_filters.png)

Lišta dole na stránce zúží seznam **bez nového spuštění vyhledávání**:
* *Hledat…*: zobrazí pouze soubory, jejichž **název** obsahuje zadaný text, průběžně při psaní, bez ohledu na velikost písmen.
* *Katalogy s výsledky*: zobrazí katalogy, ve kterých byly nalezeny výsledky. Na začátku jsou všechny zaškrtnuté; odškrtnutím katalogu skryjete jeho výsledky. *Všechno* zaškrtne všechny katalogy; *Žádné* je všechny odškrtne a nezobrazí se žádný výsledek, dokud znovu nezaškrtnete některý katalog. Tlačítko ukazuje počet zaškrtnutých katalogů.

Oba filtry platí současně. Když skončí nové vyhledávání, text se vymaže a všechny katalogy se znovu zaškrtnou.

**Vybrané výsledky skryté filtrem** zůstávají vybrané. Jejich počet se zobrazí vedle textového pole, například *Skryté vybrané výsledky: 2*.

## Místní nabídka {#file-context-menu}

![Místní nabídka souboru ve výsledcích](/img/searchresults_03_context_menu.png)

Kliknutí pravým tlačítkem na řádek otevře nabídku, která začíná názvem souboru:

| Položka | Akce |
|---------|------|
| *Otevřít soubor* | Otevře soubor ve výchozí aplikaci. |
| *Otevřít složku* | Otevře složku souboru ve správci souborů. |
| *Prozkoumat složku* | Otevře složku na stránce [Prozkoumat](Explore), uvnitř jejího katalogu. Stránka Prozkoumat pak vyplní celé okno. *Zavřít* (nebo `Esc`) na stránce Prozkoumat vrátí ke stejným výsledkům. Zkratka: `Ctrl+E` (`Cmd+E` na macOS) na vybraném výsledku. Není dostupné pro vyhledávání v připojeném disku. |
| *Zobrazit rozšířená metadata (JSON)* | Zobrazí všechna metadata uložená pro soubor jako tabulku, s tlačítkem *Kopírovat JSON*. |
| *Kopírovat název souboru bez přípony* | Zkopíruje `report_2025` z `/home/username/Documents/report_2025.pdf`. |
| *Kopírovat název souboru s příponou* | Zkopíruje `report_2025.pdf`. |
| *Kopírovat cestu ke složce* | Zkopíruje `/home/username/Documents`. |
| *Kopírovat absolutní cestu k souboru* | Zkopíruje `/home/username/Documents/report_2025.pdf`. |
| *Vypočítat kontrolní součet (SHA-256)* | Vypočítá kontrolní součet souboru a uloží ho. Zobrazeno, když soubor ještě nemá kontrolní součet. |
| *Kopírovat kontrolní součet* | Zkopíruje uložený kontrolní součet. Zobrazeno, když ho soubor má. |
| *Ověřit kontrolní součet (SHA-256)* | Znovu vypočítá kontrolní součet a porovná ho s uloženým. Pokud se liší, zobrazí se obě hodnoty s tlačítkem *Aktualizovat kontrolní součet* pro uložení nové hodnoty. |
| *Vypočítat kontrolní součet (MD5)* | Vypočítá kontrolní součet MD5 souboru a zobrazí ho s tlačítkem *Kopírovat do schránky*. Kontrolní součet MD5 se neukládá. Zobrazeno u každého souboru. |
| *Přesunout do koše* | Přesune soubor do systémového koše. |
| *Smazat soubor* | Po potvrzení soubor **trvale** smaže. Dostupné pouze tehdy, když je v [Nastavení](Settings#behavior) zapnuto *Povolit akce, které mažou soubory (bez možnosti obnovení)*. |

Když jsou výsledkem složky, položky týkající se názvu souboru se zobrazí, ale jsou neaktivní, stejně jako *Přesunout do koše* a *Smazat soubor*: chcete-li složku odstranit, otevřete ji pomocí *Otevřít složku* a smažte ji ve správci souborů.

Soubor přesunutý do koše nebo smazaný zmizí také ze svého katalogu a z výsledků, viz [Zmizelé soubory](#files-gone).

## Akce s výsledky {#batch-process}
Seznam vedle *Exportovat* volí akci a tlačítko vedle něj ji spustí:

| Zaškrtnuté výsledky | Tlačítko | Akce se použije na |
|---------------------|----------|--------------------|
| **Žádné** | *Spusťte proces u všech výsledků* | Všechny výsledky. V [režimu výběru](#select-results) je tlačítko neaktivní, dokud není zaškrtnut některý výsledek. |
| **Jeden nebo více** | *Spusťte proces u vybraných výsledků* | Pouze zaškrtnuté výsledky, v režimu výběru i mimo něj, **včetně těch skrytých filtrem**. |

Dostupné akce:

| Akce | Popis |
|------|-------|
| *Exportovat do CSV* | Uloží výsledky do souboru CSV ve složce sbírky (v režimu *Hostováno* do domovské složky); po dokončení se zobrazí jeho cesta a kliknutím na ni se soubor otevře. |
| *Exportovat do katalogu* | Uloží výsledky jako nový katalog pod virtuální zařízení *Výsledky vyhledávání* (viz [Zařízení](Devices)). |
| *Kopírovat soubory* | Zkopíruje nalezené soubory do zvolené složky, viz [níže](#copy-files). Není dostupné, když výsledky obsahují jen složky. |
| *Přesunout soubory* | Přesune nalezené soubory do zvolené složky, viz [níže](#move-files). Není dostupné, když výsledky obsahují jen složky. |
| *Otevřít pomocí* | Otevře nalezené soubory ve zvolené aplikaci, viz [níže](#open-with). Není dostupné, když výsledky obsahují jen složky. |
| *Ověřit kontrolní součty* | Po potvrzení vypočítá kontrolní součty výsledků a porovná je s uloženými. Zpráva uvede počet souborů shodných, neshodných, nově vypočítaných a s chybou. |
| *Extrahovat metadata* | Po potvrzení přečte metadata výsledků a uloží je. Zpráva uvede počet souborů aktualizovaných, přeskočených a s chybou. |
| *Přesunout do koše* | Po potvrzení přesune výsledky do koše. Není dostupné, když výsledky obsahují jen složky. |
| *Smazat* | Po potvrzení **trvale** smaže výsledky. Dostupné pouze tehdy, když je v [Nastavení](Settings#behavior) zapnuto *Povolit akce, které mažou soubory (bez možnosti obnovení)*, a ne tehdy, když výsledky obsahují jen složky. |

### Zmizelé soubory po akci {#files-gone}
Po akci *Přesunout do koše*, *Smazat*, *Smazat soubor* nebo *Přesunout soubory* se soubory, které ve své složce už opravdu nejsou, odstraní:
* **Ze svého katalogu:** aktualizuje se jeho počet souborů a velikost, i u zařízení nad ním. Katalog není třeba aktualizovat.
* **Ze seznamu výsledků:** ostatní zaškrtnuté výsledky zůstanou zaškrtnuté.

Co se nezmění:
* **Soubory, u kterých akce selhala**, zůstanou v katalogu i ve výsledcích.
* **Jiný katalog, který uvádí stejný soubor**, si ho ponechá, dokud tento katalog neaktualizujete, pokud nebyl součástí akce i tento výsledek.
* **[Archivované](Devices#archive) katalogy** soubor stále uvádějí.
* **Datum aktualizace** katalogu zůstane stejné.

### Kopírovat soubory {#copy-files}
Zkopíruje nalezené soubory, nebo jen ty [vybrané](#select-results), do jedné složky, ze všech připojených zařízení:
1. **Vyberte složku.** Výběr se otevře v naposledy použité složce pro *Kopírovat soubory* (poprvé ve složce sbírky).
2. **Zkontrolujte volby** (níže) a potvrďte *OK*.
3. **Kopírování se spustí** na stránce [Záloha](BackUp#results-copy).

| Volba | Popis |
|-------|-------|
| *Složky*: *Přesně zrcadlit strukturu složek (výchozí)* | Celá cesta zachována: `/media/USB/a.jpg` → `<složka>/media/USB/a.jpg` |
| *Složky*: *Všechny soubory ve stejné cílové složce* | Všechny soubory přímo ve složce; obsazený název dostane datum: `a_20240512-143000.jpg` |
| *Po dokončení smazat odkaz a jeho dva katalogy* (ve výchozím stavu zaškrtnuto) | Po zkopírování všech souborů se odkaz a jeho katalogy smažou. Soubory zůstanou. Nezaškrtnuto: odkaz zůstane na stránce Záloha. |

![Dialog Kopírovat soubory: počet výsledků, cílová složka a dvě volby](/img/searchresults_04_copy_files.png)

* **Nic se nepřepíše** ve zvolené složce.
* **Zrušení** v kterémkoli kroku nic nevytvoří.
* **Sestava:** [sestava Zálohy](BackUp#run) uvede každý zkopírovaný soubor a každý nezkopírovaný soubor s důvodem (zařízení není připojené, soubor byl od vyhledávání přesunut nebo smazán).
* **V pozadí** Katalog vytvoří odkaz *Záloha výsledků* a dva katalogy pod zařízením *Výsledky vyhledávání* (viz [Odkazy výsledků](BackUp#results-copy)).

### Přesunout soubory {#move-files}
Stejné jako *Kopírovat soubory*, ale soubory se **přesouvají**: každý soubor opustí zdroj, jakmile je zkopírován. Katalog vytvoří odkaz *Archiv výsledků*.
* **Na konci přesunu**, i když byl zastaven, přesunuté soubory zmizí ze svých původních katalogů a z výsledků, viz [Zmizelé soubory](#files-gone).
* **Pokud v zastaveném přesunu pokračujete** po restartu Katalogu nebo po otevření jiné sbírky, původní katalogy zůstanou beze změny: aktualizujte je.

### Otevřít pomocí {#open-with}
Otevře nalezené soubory, nebo jen ty [vybrané](#select-results), najednou v jedné aplikaci, například pro převod souborů `.wav` v aplikaci SoundConverter nebo přejmenování souborů v aplikaci KRename.

| *Aplikace* | Jak |
|------------|-----|
| **Vybrat program** | Tlačítko složky (*Vyberte cestu*). |
| **Zadat jeho příkaz** | Například `krename`, v případě potřeby s volbami. |
| **Použít znovu** | Již spuštěné aplikace jsou v seznamu, naposledy použitá jako první. Tlačítko koše (*Odebrat*) aplikaci ze seznamu odebere. |

* **Více souborů:** aplikace musí umět přijmout více souborů najednou.
* **Nedostupné soubory** (zařízení není připojené, soubor byl přesunut nebo smazán) se vynechají a zobrazí se jejich počet.
* **Poté aktualizujte katalogy**, pokud aplikace soubory přejmenovala, převedla nebo přesunula: Katalog nesleduje, co aplikace dělá.
* **Seznam aplikací** je uložen v [souboru s nastavením](Settings#app-information).

#### Verze Flatpak {#open-with-flatpak}
Akce *Otevřít pomocí* je skrytá, dokud Katalogu nepovolíte spouštět jiné aplikace:
1. **Spusťte tento příkaz** v terminálu:
   ```
   flatpak override --user --talk-name=org.freedesktop.Flatpak io.github.stephanecouturier.Katalog
   ```
2. **Restartujte Katalog.** *Otevřít pomocí* je nyní v seznamu akcí.
3. **Zadejte příkaz** aplikace: tato verze nemá tlačítko složky.

:::note
Toto oprávnění umožňuje Katalogu spustit **jakýkoli program** ve vašem počítači.
:::

## Vývoj
* Viz backlog [vývoje Vyhledávání](https://github.com/users/StephaneCouturier/projects/7/views/1?filterQuery=search).
