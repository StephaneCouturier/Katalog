---
version: "3.0"
---
# Značky
![3.0](https://img.shields.io/badge/Version-3.0-blue)

## Shrnutí
Tato stránka popisuje stránku **Značky**, kde se **složkám přiřazují značky**: například *Dovolená* složkám s fotografiemi z dovolené, ať jsou kdekoli.<br/>
Značku pak lze použít ve [Vyhledávání](Search#tags-criteria) k nalezení pouze souborů ve složkách s touto značkou.

![Stránka Značky: přidání značky a seznam aktuálních složek a značek](/img/tags_01_overview.png)

Značka se přiřazuje **cestě ke složce**, nikoli katalogu ani zařízení: platí pro každý katalog, který tuto cestu obsahuje.<br/>
Složka může mít více značek a značka může být na více složkách, ale složka má každou značku jen jednou.

## Přidání značky {#add}
1. *Složka*: zadejte cestu ke složce nebo ji zvolte pomocí *Vyberte složku*. Je již vyplněna, pokud byla stránka Značky otevřena volbou *Označit tuto složku značkou* na stránce [Prozkoumat](Explore#tag-folder).
1. *Značka*: zvolte existující značku ze seznamu nebo zadejte nový název.
1. Klikněte na *Označit složku značkou*.

Když chybí složka nebo název značky, nebo když složka již tuto značku má, oznámí to zpráva v horní části stránky.<br/>
Nové přiřazení se objeví v seznamu níže.

## Aktuální složky a značky {#list}
Seznam ukazuje každou složku s její značkou.
* Seznam nad sloupcem *Značka* filtruje podle jedné značky; *Všechno* zobrazí všechny.
* Tlačítko na konci řádku (*Odebrat tuto značku*) toto přiřazení odebere. Složky ani jejích souborů se to nedotkne.

## Vývoj
Několik nápadů na rozvoj této obrazovky:
* Značky pro zařízení.
* Značky pro složky v konkrétních katalozích.
* Více viz backlog [vývoje Značek](https://github.com/users/StephaneCouturier/projects/7/views/1?filterQuery=tag).
