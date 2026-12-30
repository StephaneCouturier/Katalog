---
version: "3.1"
---
# Périphériques
![3.1](https://img.shields.io/badge/Version-3.1-blue)

## Résumé
Cette page décrit la page **Périphériques**, où les périphériques de la collection sont listés et gérés :
* le [modèle des périphériques](#model) : catalogues, stockages, périphériques virtuels et groupes,
* les [vues](#views) : tous les périphériques, stockages ou catalogues, en tableau, en cartes ou en galerie,
* les [actions de la page](#page-actions) : mettre à jour tous les catalogues actifs, instantané, nouveau groupe ou stockage,
* le [menu contextuel](#context-menu) d'un périphérique : actualiser, explorer, éditer, sommes de contrôle, diviser, attribuer, archiver, supprimer,
* l'[archivage](#archive) d'un périphérique qui n'est plus utilisé.

La modification d'un périphérique (nom, emplacement, options du catalogue, détails du stockage) est décrite sur la page [Modifier un périphérique](DevicesEdit).

![Page Périphériques : tous les périphériques sous forme d'arborescence de cartes](/img/devices_01_overview.png)

## Modèle des périphériques {#model}

### Définitions
* Un **Catalogue** est un index des fichiers d'un dossier : son **emplacement source**. Les catalogues se créent sur la page [Créer](Create).
* Un périphérique de **Stockage** est un disque ou un autre support physique où des fichiers sont stockés. Il a un emplacement où il est monté, et un espace physique.
* Un périphérique **Virtuel** regroupe d'autres périphériques. Il n'a pas de données propres, et additionne les chiffres des périphériques situés en dessous de lui.
* Un **Groupe** est un périphérique virtuel situé en haut de l'arborescence :
    * le **Groupe physique** est unique et réservé aux périphériques physiques (ordinateur, disque, téléphone…) et à leurs catalogues,
    * tout autre groupe est un **Groupe virtuel**, auquel des catalogues existants sont attribués, par exemple tous les catalogues de photos dans un groupe *Photos*.

Tout périphérique peut avoir un **commentaire** : une note libre, affichée avec son nom.

### Hiérarchie

![Hiérarchie des périphériques : groupes, périphériques virtuels, périphériques de stockage et catalogues](/img/devices_model.png)

Un catalogue appartient à un stockage, dans le Groupe physique. Il peut aussi être attribué à des périphériques virtuels des Groupes virtuels : cela permet de chercher uniquement dans ces catalogues, et de voir leurs totaux.

### Périphériques disponibles {#available}
Un périphérique est **disponible** lorsque son emplacement est accessible : le disque est connecté et monté. Son icône est affichée en couleur ; un périphérique non disponible a une icône grise.<br/>
Les catalogues des périphériques non disponibles peuvent toujours être recherchés et explorés ; seules les actions qui lisent le disque (actualiser, ouvrir, sommes de contrôle…) ont besoin du périphérique.

## Vues {#views}
La barre en haut de la page choisit ce qui est listé et comment.

| Bouton | Effet |
|--------|-------|
| *Tous les périphériques* | Toute l'arborescence : le Groupe physique avec ses stockages et catalogues, et les Groupes virtuels avec leurs périphériques attribués. |
| *Stockage* | Uniquement les périphériques de stockage. |
| *Catalogues* | Uniquement les catalogues. |
| *Tableau* | Chaque périphérique est une ligne, avec une colonne par valeur. |
| *Cartes* | Chaque périphérique est une carte, avec son nom, son commentaire, ses chiffres et un menu d'actions. |
| *Galerie* | Chaque périphérique est une carte avec une grande image en haut et ses détails en dessous. Voir [Galerie](#gallery). |
| *Tableau complet* | Dans le tableau, affiche toutes les colonnes, y compris les identifiants internes et les détails moins utilisés. |
| *Filtrer depuis la sélection* | Liste uniquement le périphérique sélectionné sur la page [Sélection](Selection) et les périphériques situés en dessous de lui. |

Les choix sont conservés pour chaque collection. *Cartes* est l'affichage par défaut.

### Totaux
Avec *Stockage* ou *Catalogues*, une barre sous les boutons donne les totaux des périphériques listés :
* *Catalogues* : nombre de catalogues, *Taille Totale des Fichiers*, *Nombre Total de Fichiers*,
* *Stockage* : nombre de périphériques, *Espace Total*, espace *Utilisé* et *Libre*.

Les périphériques [archivés](#archive) ne sont jamais comptés, même lorsqu'ils sont affichés.

### Tableau
* **Cliquez sur le titre d'une colonne** pour trier selon cette colonne ; cliquez à nouveau pour inverser l'ordre. Les nombres, tailles et dates sont triés selon leur valeur.
* **Faites glisser** la ligne entre deux titres de colonnes pour changer la largeur d'une colonne ; **double-cliquez** dessus pour ajuster la colonne à son contenu. Les largeurs de *Nom* et *Emplacement* sont conservées, séparément pour chaque vue.
* Dans *Tous les périphériques*, la flèche devant un nom replie ou déplie les périphériques situés en dessous.
* **Faites un clic droit** sur une ligne (ou un appui long) pour ouvrir le même [menu contextuel](#context-menu) que sur une carte.
* Le clavier fonctionne comme dans les [résultats de recherche](SearchResults#keyboard). Dans *Tous les périphériques*, `←` et `→` replient et déplient aussi la ligne sélectionnée.

Colonnes principales :

| Vue | Colonnes |
|-----|----------|
| *Tous les périphériques* | *Nom*, *Nombre de fichiers*, *Taille Totale*, *Espace utilisé*, *Espace libre*, *Espace total*, *Date de mise à jour*, *Emplacement*. |
| *Stockage* | *Nom*, *ID de stockage*, *Nombre de fichiers*, *Taille Totale*, *Espace utilisé*, *Espace libre*, *Espace total*, *Date de mise à jour*, *Emplacement*, *Libellé*, *Système de fichiers*. |
| *Catalogues* | *Nom*, *Nombre de fichiers*, *Taille Totale*, *Date de mise à jour*, *Emplacement*, *Type de Fichier*, *Caché*, *Métadonnées*, *Somme de contrôle*, *Stockage parent*. |

*Tableau complet* ajoute, selon la vue : *Type de périphérique*, *Actif*, les identifiants, *Type*, *Marque*, *Modèle*, *Numéro de Série*, *Date de Fabrication*, *Commentaire 1* à *Commentaire 3*, *Version de l'application*, et en mode Mémoire *Date de chargement* et *Emplacement du fichier*.

![Page Périphériques : liste des stockages en tableau, avec la barre des totaux](/img/devices_02_table.png)

### Cartes {#cards}
Une carte montre l'icône et le nom du périphérique, son commentaire, et une ligne avec son type, son nombre de fichiers et sa taille, l'espace utilisé, libre et total pour un stockage, et la date de sa dernière mise à jour.<br/>
Un stockage qui a une [image](DevicesEdit#picture) l'affiche aussi, en petit, à droite de la carte : cliquez dessus pour l'ouvrir en taille réelle.<br/>
Dans *Tous les périphériques*, les cartes sont en retrait pour montrer l'arborescence, et la flèche à droite d'une carte replie ou déplie les périphériques situés en dessous.<br/>
Le bouton de menu à droite d'une carte, un clic droit ou un appui long ouvre le [menu contextuel](#context-menu).

![Page Périphériques : périphériques de stockage en cartes, avec leurs petites images](/img/devices_03_cards.png)

### Galerie {#gallery}
La galerie est une grille de cartes de même largeur, avec autant de colonnes que la fenêtre peut en contenir.
* **Image** : affichée en grand en haut de la carte. Cliquez dessus pour l'ouvrir en taille réelle.
* **Sans image** : les catalogues, les périphériques virtuels et les stockages sans image affichent à la place une grande icône de leur type.
* **Texte** : le nom, le commentaire et les mêmes détails que dans *Cartes* sont sous l'image.
* **Actions** : le bouton de menu d'une carte, un clic droit ou un appui long ouvre le même [menu contextuel](#context-menu) que dans *Cartes*.
* **Ordre** : dans *Tous les périphériques*, les cartes suivent l'ordre de l'arborescence, sans retrait. Tous les périphériques sont affichés, y compris ceux repliés dans *Cartes* ou *Tableau*.

![Page Périphériques : périphériques de stockage en galerie, avec leurs images](/img/devices_04_gallery.png)

Pour ajouter une image à un périphérique de stockage, voir [Modifier un périphérique](DevicesEdit#picture).

## Actions de la page {#page-actions}

| Action | Description |
|--------|-------------|
| *Tous les actifs* | Met à jour tous les catalogues **disponibles** situés sous le périphérique sélectionné sur la page [Sélection](Selection) (toute la collection lorsque *Tous* est sélectionné). Une question propose d'abord d'afficher un résumé pour chaque catalogue (*Oui*), uniquement le résultat global (*Non*), ou d'annuler. |
| *Stop* | Arrête la mise à jour en cours. |
| *Instantané* | Enregistre les chiffres actuels de toute la collection (fichiers et taille des catalogues, espace libre et total des stockages), pour les [Statistiques](Statistics). Un résumé montre les nouveaux totaux et ce qui a changé depuis l'instantané précédent. |
| *Insérer un groupe virtuel* | Crée un nouveau Groupe virtuel et l'ouvre dans [Modifier un périphérique](DevicesEdit). |
| *Ajouter un Stockage* | Crée un nouveau périphérique de stockage dans le Groupe physique et l'ouvre dans [Modifier un périphérique](DevicesEdit). |
| *Fermer* | Ferme la page (également `Échap`). |

Les mises à jour demandées pendant qu'une autre est en cours ne sont pas perdues : elles attendent dans une file d'attente, affichée dans le panneau d'activité (voir [Interface](Interface)).

## Menu contextuel {#context-menu}

![Menu contextuel d'une carte de catalogue](/img/devices_03_context_menu.png)

Le menu commence par le nom du périphérique. Ses éléments dépendent du type de périphérique :

| Élément | Pour | Action |
|---------|------|--------|
| *Chercher* | Tous | Sélectionne le périphérique et ouvre la page [Chercher](Search). |
| *Actualiser* | Stockage, Virtuel, Catalogue disponible | Relit les fichiers depuis le périphérique et met à jour le catalogue. Sur un périphérique de stockage ou virtuel, met à jour tous les catalogues situés en dessous. |
| *Explorer* | Catalogue | Ouvre le catalogue dans la page [Explorer](Explore). |
| *Modifier* | Tous | Ouvre le périphérique dans [Modifier un périphérique](DevicesEdit). |
| *Dupliquer* | Catalogue ou stockage dans le Groupe physique | Crée une copie nommée `<nom> (2)`, sans relire le périphérique. Un catalogue est copié avec ses fichiers ; un périphérique de stockage est copié sans ses catalogues et reçoit un nouvel ID de stockage. |
| *Ouvrir le dossier* | Périphériques ayant un emplacement | Ouvre l'emplacement dans le gestionnaire de fichiers. |
| *Filelight* | Stockage et Catalogue disponibles | Ouvre [Filelight](https://apps.kde.org/filelight/) sur l'emplacement, pour voir ce qui occupe l'espace. Nécessite que Filelight soit installé. |
| *Vérifier les sommes de contrôle* | Catalogue | Calcule à nouveau les sommes de contrôle de tous les fichiers et les compare à celles enregistrées, après confirmation. Un rapport donne le nombre total de fichiers, et ceux vérifiés, non concordants et manquants. |
| *Vérifier les types MIME* | Catalogue disponible | Lit le contenu de chaque fichier pas encore vérifié, pour trouver son type réel, et corrige le type déduit de l'extension lors de l'indexation. Lorsqu'un type diffère de l'extension, un message donne le nombre de différences et l'emplacement d'un rapport enregistré dans le dossier de la collection (le dossier personnel en mode *Hébergé*), avec *Ouvrir le rapport*. Non disponible pendant une autre opération sur un périphérique ou pendant une recherche. |
| *Diviser le catalogue par sous-dossier* | Catalogue | Voir [Diviser un catalogue](#split). |
| *Diviser le catalogue par type de fichier* | Catalogue | Voir [Diviser un catalogue](#split). |
| *Ajouter un périphérique virtuel* | Virtuel | Crée un périphérique virtuel sous celui-ci et l'ouvre dans [Modifier un périphérique](DevicesEdit). |
| *Ajouter un périphérique de stockage* | Virtuel, dans le Groupe physique | Crée un périphérique de stockage sous celui-ci et l'ouvre dans [Modifier un périphérique](DevicesEdit). |
| *Attribuer le catalogue sélectionné* | Virtuel, dans un Groupe virtuel | Attribue à ce périphérique virtuel le catalogue sélectionné sur la page [Sélection](Selection). Disponible lorsqu'un catalogue est sélectionné. |
| *Désattribuer ce catalogue*, *Désattribuer ce stockage* | Catalogue ou stockage dans un Groupe virtuel, sauf les catalogues créés par Katalog (résultats de recherche, Sauvegarde de résultats, Archive de résultats) | Retire le périphérique de ce périphérique virtuel, après confirmation. Le périphérique lui-même est conservé. |
| *Archiver*, ou *Restaurer* lorsqu'il est archivé | Tous, sauf le *Groupe physique* et *Résultats de recherche* | Retire le périphérique de la collection actuelle, ou l'y remet. Voir [Archiver un périphérique](#archive). |
| *Supprimer ce catalogue*, *Supprimer ce stockage*, *Supprimer* | Tous les autres | Supprime le périphérique de la collection, après confirmation. Un périphérique qui a encore des périphériques en dessous de lui, même archivés, ne peut pas être supprimé. Les liens de [Sauvegarde](BackUp) qui utilisent le périphérique sont supprimés avec lui ; la confirmation en donne le nombre. Les fichiers sur le disque ne sont pas touchés. |

### Diviser un catalogue {#split}
Un catalogue peut être remplacé par plusieurs catalogues plus petits. Le catalogue d'origine est supprimé : **cette opération ne peut pas être annulée.**

* *Diviser le catalogue par sous-dossier* : crée un catalogue pour chaque sous-dossier situé directement sous l'emplacement source, nommé `<nom du catalogue>_<sous-répertoire>`, et un catalogue nommé `<nom du catalogue>_(root)` pour les fichiers situés directement dans l'emplacement source. Une confirmation est d'abord demandée.
* *Diviser le catalogue par type de fichier* : crée un catalogue par type de fichier trouvé (Audio, Image, Texte, Vidéo, Autre), sur le même emplacement source. La boîte de dialogue propose :
    * *Vérifier puis diviser* : lance d'abord *Vérifier les types MIME*, pour un résultat exact, puis divise. Disponible lorsque le périphérique est disponible.
    * *Diviser sans vérifier* : utilise les types de fichiers déjà enregistrés dans le catalogue.

## Archiver un périphérique {#archive}
Archivez un périphérique hors d'usage, vendu ou remplacé : Katalog en garde la trace, mais le retire de la collection actuelle. Les fichiers sur le disque ne sont pas touchés, et rien n'est perdu : fichiers indexés, étiquettes et statistiques sont conservés.

* **Archiver** : *Archiver* dans le menu contextuel d'un catalogue, d'un stockage ou d'un périphérique virtuel, sur cette page ou sur la page [Sélection](Selection#context-menu).
* **Confirmation** : demandée seulement lorsque des liens de [Sauvegarde](BackUp) utilisent le périphérique, avec le nombre de liens qui seront masqués.
* **Voir les périphériques archivés** : ils sont masqués par défaut. Cochez *Afficher les archivés* dans les [options d'affichage](Selection#display-options) de la page Sélection pour les afficher, atténués, sur les deux pages.
* **Restaurer** : *Restaurer* dans le même menu remet le périphérique dans la collection actuelle, sans nouvelle analyse.
* **Tous ses emplacements dans l'arborescence** : un périphérique attribué à des périphériques virtuels est archivé ou restauré partout à la fois.

### Ce qui peut être archivé ou restauré {#archive-order}

| Périphérique | *Archiver* | *Restaurer* |
|--------------|------------|-------------|
| Catalogue | Toujours | Lorsque ni son stockage ni un périphérique virtuel auquel il est attribué n'est archivé |
| Stockage, Virtuel | Lorsqu'il est vide, ou que tout ce qui est en dessous de lui est déjà archivé | Lorsque le périphérique au-dessus de lui n'est pas archivé. Les périphériques en dessous de lui restent archivés : restaurez-les un par un. |

*Archiver* et *Restaurer* sont désactivés lorsque ce n'est pas le cas, et pendant une autre opération (mise à jour, recherche, sauvegarde…).

### Ce qui change pour un périphérique archivé {#archive-effects}

| Domaine | Effet |
|---------|-------|
| [Recherche](Search) | Ignoré, sauf si le périphérique archivé est lui-même sélectionné. |
| [Explorer](Explore) | Un catalogue archivé peut toujours être ouvert, ainsi que ses fichiers lorsque le disque est connecté. |
| Mise à jour | Ignoré par toutes les mises à jour, y compris *Tous les actifs*. |
| Modifications | Lecture seule : ni modification, ni duplication, ni vérification, ni division, ni attribution tant qu'il n'est pas restauré. Il peut être supprimé. |
| Totaux | Ses fichiers, sa taille et son espace ne sont plus comptés dans les périphériques au-dessus de lui. |
| [Statistiques](Statistics) | Ses relevés passés sont conservés, et aucun nouveau n'est ajouté. |
| [Sauvegarde](BackUp) | Les liens qui l'utilisent sont masqués et ne s'exécutent pas. Ils reviennent inchangés une fois le périphérique restauré. |
| Listes de périphériques | Non proposé pour un nouveau catalogue, un périphérique parent, un lien de sauvegarde ou une comparaison dans Recherche. |

:::note
* **Pas un lien de sauvegarde** : *Archive de catalogue* et *Archive de résultats* sont des [types de lien](BackUp#type) qui **déplacent des fichiers**. Archiver un périphérique ne déplace rien.
* **Versions plus anciennes** : Katalog 3.1 et les versions antérieures ignorent l'état archivé, et traitent ces périphériques comme actuels. En mode *Mémoire*, l'état est perdu lorsqu'elles enregistrent les périphériques.
:::

## Développement
* Voir le backlog du [développement des Périphériques](https://github.com/users/StephaneCouturier/projects/7/views/1?filterQuery=devices).
