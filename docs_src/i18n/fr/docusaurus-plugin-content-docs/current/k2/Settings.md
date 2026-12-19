---
version: "2.13"
displayed_sidebar: tutorialSidebar
---
# Paramètres
![2.13](https://img.shields.io/badge/Version-2.13-blue)

:::info Katalog 2
Cette page est une copie de la documentation de **Katalog 2** (2.13), conservée pour référence. Pour Katalog 3, voir la [documentation actuelle](../Overview).
:::


## Résumé
Cette page décrit toutes les fonctionnalités de l'écran **Paramètres** et comment les utiliser.
* Gestion des données et des collections
  * Dossier de collection et mode de données (Mémoire / Fichier / Hébergé)
  * [Import et mise à jour de collection](Settings#import-update) : importer des périphériques depuis une autre collection ou actualiser les périphériques précédemment importés
  * [Dossier d'images](Settings#images-folder) : configurer l'emplacement des images des périphériques
* Langue et thème
* À propos

![Aperçu général de l'écran Paramètres](/img/k2/screen_settings_01.png)

## Gestion des données et des collections

### Collection

Une collection est un groupe unique de périphériques et toutes les informations associées telles que les statistiques.<br/>
Le *dossier de Collection* est le dossier sur votre ordinateur dans lequel toutes les données d'une collection sont stockées.<br/>
Il est possible d'avoir plusieurs Collections.

### Modes de données
Katalog propose 3 "*Modes de données*" ou différentes manières de stocker et de gérer les données.

Remarque : changer de mode nécessite de cliquer sur *Appliquer et redémarrer*.

| Mode | Type de base de données | Stockage de données | Fichiers | Vitesse de recherche | Vitesse de catalogage |
| -------| -------------------|---|---|---|---|
| **Mémoire** | mémoire informatique | dans les fichiers .csv séparés par des tabulations (pour les périphériques, les statistiques, etc.) et dans les fichiers .idx (pour les listes de fichiers de catalogues) | Meilleur pour une synchronisation régulière des fichiers vers un cloud | Vitesse de recherche la plus rapide une fois les catalogues en mémoire (temps plus long lors de la première utilisation d'un catalogue) | Légèrement plus rapide |
| **Fichier** (par défaut) | Fichier SQLite, faible utilisation de la mémoire | le tout dans le fichier SQLite | toutes les données regroupées dans un seul fichier pouvant atteindre plusieurs centaines de Mo | Plus rapide pour la première recherche, plus lente pour les recherches répétitives dans une grande collection | Légèrement plus lent |
| **Hébergé** | Serveur MySQL/MariaDB | toutes les données stockées dans le serveur de base de données hébergé | Données centralisées sur un serveur, accessibles depuis plusieurs machines sur le réseau | Performances de requête côté serveur, adapté aux grandes collections | Légèrement plus lent (surcharge réseau) |

![Diagramme des modes de données](/img/settings_database-model.png)

### Mode mémoire de base de données {#database-memory-mode}
![Paramètres du mode mémoire affichant l'emplacement du dossier de collection et les options associées](/img/k2/screen_settings_02_memory.png)

Actions du dossier de collection :
* Saisir l'emplacement du dossier Collection et appuyer sur Entrée pour charger la collection
* Sélectionner l'emplacement du dossier Collection et charger la collection
* Ouvrir le dossier de collection dans le gestionnaire de fichiers par défaut du système
* *Exporter vers un fichier SQLite* : exporter la collection vers un fichier de base de données SQLite unique, pour basculer vers le mode *Fichier*

Paramètres du mode mémoire :
* *Sauvegarde* : activer ou désactiver (par défaut) la conservation d'une copie d'un catalogue avant de le mettre à jour (la copie aura une extension `.bak`)
* *Démarrage* : activer ou désactiver (par défaut) le préchargement des derniers catalogues utilisés (dernière sélection) pour obtenir une recherche plus rapide
* *Démarrage* : activer ou désactiver (par défaut) le chargement du dernier catalogue ouvert dans l'écran [Explorer](Explore)

### Mode fichier de base de données
![Paramètres du mode fichier affichant l'emplacement du fichier de base de données et les options associées](/img/k2/screen_settings_03_file.png)

Actions du fichier de collection :
* Saisir l'emplacement du fichier et appuyer sur Entrée pour charger la collection
* *Sélectionner et ouvrir le fichier de base de données* : sélectionner et charger un fichier de collection existant
* *Modifier* : ouvrir la base de données SQLite dans un éditeur de base de données (ex : [SQLite Browser](http://sqlitebrowser.org))
* *Nouveau* : créer un nouveau fichier de collection et le charger
* *Exporter vers le mode mémoire (csv)* : exporter la collection vers des fichiers CSV et d'index, pour basculer vers le mode *Mémoire*

### Mode hébergé de base de données
![Paramètres du mode hébergé affichant les champs de connexion au serveur](/img/k2/screen_settings_05_hosted.png)

Les données de la collection sont enregistrées dans une base de données hébergée sur un serveur local ou réseau (MySQL/MariaDB).

Paramètres de connexion :
* **Nom d'hôte** — le nom d'hôte ou l'adresse IP du serveur de base de données (par défaut : `localhost`)
* **Nom de la base de données** — le nom de la base de données sur le serveur
* **Port** — le numéro de port (par défaut : `3306` pour MySQL/MariaDB)
* **Nom d'utilisateur** — le nom d'utilisateur de la base de données
* **Mot de passe** — le mot de passe de la base de données

Remplir tous les champs et cliquer sur *Appliquer et redémarrer* pour se connecter.

#### Export
Une collection hébergée peut être exportée vers un format local pour une utilisation hors ligne ou pour la partager :
* *Exporter vers un fichier SQLite* : exporter l'intégralité de la collection hébergée vers un fichier SQLite local (mode *Fichier*)
* *Exporter vers le mode mémoire (csv)* : exporter la collection vers des fichiers CSV et d'index (mode *Mémoire*)

#### Sécurité
* Seuls les noms d'hôtes **locaux** (localhost, 127.x.x.x) et de **réseau privé** (192.168.x.x, 10.x.x.x, 172.16-31.x.x) sont acceptés. Les adresses IP publiques et les noms de domaine sont rejetés.
* Lors de la connexion à une adresse réseau privée, une boîte de dialogue de confirmation s'affiche avant de procéder.

#### Prérequis
* Un serveur MySQL/MariaDB doit être en cours d'exécution et accessible.
* La base de données doit déjà exister sur le serveur (Katalog créera automatiquement les tables requises).
* Le pilote SQL Qt correspondant doit être installé (`QMYSQL` pour MySQL/MariaDB).

### Résumé des exports de collection

Chaque mode peut être exporté vers un autre format. Les collections exportées peuvent ensuite être ouvertes directement dans le mode cible, ou utilisées comme source pour importer des périphériques dans une autre collection (voir [Import et mise à jour](#import-update)).

| Mode actuel | Export vers fichier SQLite | Export vers mode mémoire |
|---|---|---|
| **Mémoire** | ✅ | — |
| **Fichier** | — | ✅ |
| **Hébergé** | ✅ | ✅ |

> L'import et la mise à jour depuis une collection hébergée nécessitent une étape d'export intermédiaire : exporter d'abord vers le mode Fichier ou Mémoire, puis utiliser la collection exportée comme source d'import.

### Import et mise à jour {#import-update}

<!-- screenshot: screen_import_01.png -->

Katalog peut importer des périphériques depuis une autre collection, ou rafraîchir le contenu des catalogues de périphériques précédemment importés lorsque la source change.

**Source et cible**

* La collection **source** est une collection Katalog existante ouverte en lecture seule — elle n'est jamais modifiée.
* La **cible** est la collection active actuelle dans laquelle les périphériques et catalogues sont ajoutés.

![Page Paramètres montrant un exemple de collection importée](/img/k2/screen_settings_06_import_collection.png)

**Ce qui est importé**

Les périphériques, leurs catalogues, les index de fichiers des catalogues, les statistiques, les liens de sauvegarde et les paramètres de dossiers exclus sont transférés. La structure de dossiers de la source est préservée dans la cible en insérant les niveaux parents nécessaires comme périphériques conteneurs. Si un nom de périphérique ou de catalogue existe déjà dans la cible, il est automatiquement renommé (par exemple, `Mon Disque (2)`) pour éviter les conflits.

**Opérations**

| Opération | Description |
|---|---|
| *Importer le périphérique sélectionné* | Importe un périphérique et tout son contenu depuis la source dans la cible. Sélectionner la collection source, choisir un périphérique dans l'arborescence source, puis cliquer sur *Importer le périphérique sélectionné*. Sélectionner la racine de la collection importe tous les périphériques et inclut également les étiquettes. |
| *Mettre à jour le périphérique sélectionné* | Rafraîchit le contenu des catalogues d'un périphérique précédemment importé avec les dernières données de sa source. La source est rouverte automatiquement — inutile de la rechercher à nouveau. Les périphériques conteneurs dans la hiérarchie cible ne sont pas affectés. |

:::note
*Mettre à jour le périphérique sélectionné* n'est actif que lorsque le périphérique sélectionné (ou l'un de ses enfants) a été précédemment importé et possède encore un lien valide vers une collection source.
:::

**Rapport de mise à jour**

À la fin d'une mise à jour, Katalog affiche un résumé des changements :

* le nombre de catalogues mis à jour,
* le nombre total de fichiers avant et après, avec la variation nette,
* la taille totale des fichiers avant et après, avec la variation nette.

L'état de l'opération (en cours, terminée ou en erreur) est également affiché dans la barre d'état, de manière cohérente avec les autres opérations de Katalog.

**Format de la collection source**

| Format source | Comment ouvrir |
|---|---|
| **Mémoire** (dossier CSV) | Sélectionner le dossier de la collection |
| **Fichier** (fichier SQLite `.db`) | Sélectionner le fichier `.db` |
| **Hébergé** (MySQL/MariaDB) | Exporter d'abord vers le mode *Fichier* ou *Mémoire* (voir [export du mode hébergé](#export)), puis utiliser la collection exportée comme source |

### Dossier d'images {#images-folder}

Le *Dossier d'images* est le dossier où sont stockées les images des périphériques. Il s'agit d'un paramètre par collection.

* Saisir un emplacement directement dans le champ et appuyer sur Entrée, ou cliquer sur *Sélectionner* pour parcourir.
* Par défaut : `<dossier_collection>/images` si non configuré.

Les images placées dans ce dossier peuvent ensuite être associées aux périphériques de stockage dans l'écran [Périphériques](DevicesStorage#device-picture).

## Langue et thème
* Choisir la langue de l'application.
* Choisir le thème de l'application et redémarrer pour l'appliquer.
* Option pour utiliser une taille d'icône plus grande.
* Option pour activer le tri des fichiers sensible à la casse.
* Bouton pour *Ouvrir le fichier de paramètres* (fichier local où les options de Katalog et les dernières sélections sont stockées).

### Thèmes
| Thème Katalog | Contexte d'utilisation |
|---|---|
| Thème par défaut | s'adapte automatiquement à tous les systèmes d'exploitation et thèmes clairs/sombres |
| Katalog Color (clair) | uniquement pour les thèmes de bureau clairs (ne convient pas aux thèmes sombres) |
| Katalog Color (sombre) | uniquement pour les thèmes de bureau sombres (ne convient pas aux thèmes clairs) |

Exemples :

- Bureau clair / Katalog Color (clair)
![Bureau clair avec le thème Katalog Color clair](/img/k2/settings-themes-light-desktop-katalog-colors-light.png)

- Bureau sombre / Katalog Color (sombre)
![Bureau sombre avec le thème Katalog Color sombre](/img/k2/settings-themes-dark-desktop-katalog-colors-dark.png)

- Bureau sombre / Thème par défaut
![Bureau sombre avec le thème par défaut](/img/k2/settings-themes-dark-desktop-default-theme.png)

## À propos
* Version et date de l'application.
* Option pour rechercher une nouvelle version au démarrage.
* Bouton pour ouvrir ce site de documentation.
* Bouton pour ouvrir les notes de version.
* Bouton **« Copier les informations de version et de système »** : copie en une seule étape la version de Katalog et les informations sur votre environnement dans le presse-papiers, prêtes à être collées dans un rapport de bogue. Un message de confirmation « Informations de version et de système copiées dans le presse-papiers » s'affiche.

Le texte copié contient : la version et la date de publication de Katalog, les versions de Qt et de KDE Frameworks, le système d'exploitation, le noyau et l'architecture du processeur, la langue de l'interface, ainsi que le mode de base de données et sa version de schéma.

Il ne contient volontairement rien qui puisse vous identifier ou identifier vos données, afin que vous puissiez le publier en toute confiance : aucun emplacement de fichier ou de dossier, aucun nom de collection, aucun nom d'ordinateur ni d'utilisateur, et aucune information sur une connexion à une base de données hébergée — ni adresse, ni nom de base de données, ni utilisateur, ni mot de passe.

Le texte copié est toujours en anglais, quelle que soit la langue de l'interface : des noms de champs en anglais permettent aux développeurs de lire tous les rapports de bogue. Seuls le bouton et son message de confirmation sont traduits.
