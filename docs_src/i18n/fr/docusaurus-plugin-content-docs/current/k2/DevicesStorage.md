---
version: "2.13"
displayed_sidebar: tutorialSidebar
---
# Périphériques : Stockage
![2.13](https://img.shields.io/badge/Version-2.13-blue)

:::info Katalog 2
Cette page est une copie de la documentation de **Katalog 2** (2.13), conservée pour référence. Pour Katalog 3, voir la [documentation actuelle](../Overview).
:::


## Résumé
Cette page décrit toutes les fonctionnalités de la vue **Liste de stockage** de l'écran [Périphériques](Devices).

Un périphérique de **Stockage** représente un lecteur physique, un disque ou tout autre support de stockage à partir duquel un ou plusieurs catalogues peuvent être créés.

Les données associées à un périphérique de stockage combinent trois types d'informations :
- *Physiques* : **espace libre**, **espace utilisé**, **espace total**, **libellé**, **système de fichiers** — lus depuis le lecteur lorsqu'il est connecté.
- *Calculées* : **nombre total de fichiers** et **taille totale des fichiers** — dérivés automatiquement des catalogues associés à ce stockage.
- *Définies par l'utilisateur* : **emplacement**, **type**, **marque**, **modèle**, **numéro de série**, **date de construction**, **commentaires**.

Les périphériques de stockage ne peuvent être placés qu'à l'intérieur du *Groupe Physique* et de ses sous-éléments.

![Liste de stockage affichant les périphériques avec l'utilisation d'espace et le nombre de catalogues associés](/img/k2/devices_storage_01.png)

## Liste et sélection
La liste des périphériques de stockage peut être restreinte à l'aide du panneau **[Sélection](Selection)** à gauche.

Lorsque l'emplacement d'un périphérique de stockage pointe vers un emplacement connecté et monté, l'icône est affichée en couleur, indiquant que le stockage est **actif**.

## Boutons d'action

| Bouton | Activé lorsque | Description |
|--------|---------------|-------------|
| *Mettre à jour* | Un périphérique de stockage est sélectionné | Met à jour le périphérique de stockage sélectionné et tous ses catalogues associés |

:::note
Le bouton *Tous les actifs* n'est pas disponible dans la vue Liste de stockage — il n'est actif que dans la vue Liste des catalogues.
:::

## Menu contextuel {#storage-context-menu}

Un clic droit sur un périphérique de stockage ouvre un menu contextuel :

![Menu contextuel d'un périphérique de stockage affichant les actions disponibles](/img/k2/devices_storage_02_context.png)

| Action | Condition | Description |
|--------|-----------|-------------|
| *Mettre à jour* | Toujours | Met à jour le périphérique de stockage sélectionné et tous les catalogues en dessous |
| *Modifier* | Toujours | Ouvre le [panneau de modification](#edit) pour changer les champs du périphérique de stockage |
| *Ouvrir le dossier* | Emplacement défini | Ouvre l'emplacement du stockage dans le gestionnaire de fichiers |
| *Filelight* | Stockage actif uniquement | Ouvre [Filelight](https://apps.kde.org/filelight/) dans l'emplacement du stockage |
| *Désaffecter ce stockage* | Stockage dans un sous-groupe | Retire le stockage de son périphérique virtuel parent (le stockage lui-même n'est pas supprimé) |
| *Supprimer ce stockage* | Toujours | Supprime définitivement le périphérique de stockage (uniquement possible si aucun catalogue ne lui est associé) |

## Modifier {#edit}

Le panneau de modification permet de changer tous les champs du périphérique de stockage :

![Panneau de modification d'un périphérique de stockage affichant tous les champs configurables](/img/k2/devices_storage_03_edit.png)

| Champ | Description |
|-------|-------------|
| *Nom du périphérique* | Le nom affiché du périphérique de stockage |
| *Emplacement source* | Le point de montage ou emplacement racine du périphérique (ex. `/media/user/MonDisque` sous Linux, `E:\` sous Windows) |
| *Type* | Le type de périphérique (ex. disque interne, disque externe, USB, NAS…) |
| *Libellé* | Le libellé du système de fichiers du lecteur |
| *Système de fichiers* | Le type de système de fichiers (ex. ext4, NTFS, exFAT…) |
| *Marque* | Le fabricant du lecteur |
| *Modèle* | Le nom du modèle du lecteur |
| *Numéro de série* | Le numéro de série du lecteur |
| *Date de construction* | La date de fabrication du lecteur |
| *Commentaire 1 / 2 / 3* | Champs de texte libre pour des notes |
| *Image* | Une image associée à ce stockage — voir [Image du périphérique](#device-picture) ci-dessous |
| *Périphérique parent* | Le périphérique virtuel ou groupe auquel ce stockage appartient |

### Changement de l'emplacement source {#storage-path-change}

Lorsque l'*Emplacement source* est modifié et enregistré, Katalog détecte le changement et propose trois options pour mettre à jour tous les index de catalogues associés :

| Option | Description |
|--------|-------------|
| *Remplacer la racine de l'emplacement* | Met à jour instantanément tous les emplacements de fichiers et de dossiers indexés dans chaque catalogue associé en remplaçant l'ancien préfixe par le nouveau — aucun re-scan requis, fonctionne sans le périphérique connecté |
| *Re-scanner complètement* | Re-scanne tous les catalogues sous ce périphérique de stockage depuis le nouvel emplacement |
| *Ignorer* | Enregistre le nouvel emplacement sans modifier les index de catalogues |

*Remplacer la racine de l'emplacement* est l'option la plus rapide lorsque le périphérique n'a pas changé physiquement et que seul son point de montage ou sa lettre de lecteur a changé.

## Image du périphérique {#device-picture}

Il est possible d'associer une image à un périphérique de stockage pour l'identifier visuellement.

Pour l'utiliser :
1. Placer des fichiers image dans le **dossier d'images** (configurable dans [Paramètres](Settings#images-folder), par défaut `<dossier_collection>/images`).
2. Dans le panneau de modification du stockage, sélectionner l'image souhaitée dans la liste déroulante *Image* — elle liste tous les fichiers image trouvés dans le dossier d'images.
3. Enregistrer le stockage pour appliquer l'association.

Si aucune image n'est explicitement assignée, Katalog recherche un fichier nommé `<IDstockage>.jpg` dans le dossier d'images comme solution de repli.

![Périphérique de stockage avec une image associée affichée dans le panneau de modification](/img/k2/devices_storage_04_picture.png)

## Développement
Quelques idées d'évolutions pour cet écran :
* Voir la liste de [développement Périphériques](https://github.com/users/StephaneCouturier/projects/7/views/1?filterQuery=devices).
