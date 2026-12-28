# Préférences

Ouvrez **Edit → Preferences**. Changer de catégorie conserve les modifications en attente. **Apply** enregistre sans fermer, **OK** enregistre et ferme, et **Cancel** annule les changements depuis le dernier Apply.

## Général

- **Language:** choisissez la langue de l’interface ; redémarrez Perastage pour l’appliquer.
- **Units:** choisissez les unités de distance et de poids. Elles changent immédiatement.
- **Updates:** **Check on startup (recommended)** vérifie au plus une fois toutes les 24 heures. Vous pouvez supprimer les rappels d’une version. **Manual only** désactive la vérification au démarrage ; **Help → Check for Updates** reste disponible à la demande.

Les installations directes signalent uniquement les versions stables majeures et mineures sur GitHub. Le Microsoft Store gère les mises à jour de son édition. **Aide → Rechercher des mises à jour** ouvre le Store ou propose la page officielle en cas d’échec.

Sélectionnez l’italien ou le portugais du Brésil dans **Langue**, puis redémarrez pour changer la langue de l’interface et de l’aide hors ligne.

### Cache

Choisissez une taille, une valeur personnalisée en Mio ou Illimité. La limite initiale est de 5 Go. LRU supprime en premier les entrées inutilisées depuis le plus longtemps, FIFO les plus anciennes selon leur création. Les deux visent environ 90 % de remplissage. Arrêter la mise en cache conserve les entrées et ignore les écritures qui dépasseraient la limite. Appliquer active aussi une limite réduite. Les avertissements du journal sont facultatifs.

**General → Cache** affiche l’emplacement du cache en lecture seule et l’espace utilisé. **Open Cache Folder** ouvre le dossier dans le gestionnaire de fichiers. **Clear Cache...** demande confirmation et supprime immédiatement les caches Perastage régénérables, indépendamment de Apply, OK ou Cancel. La géométrie est reconstruite si nécessaire ; le catalogue GDTF est téléchargé de nouveau en ligne. Configuration, journaux, identifiants, bibliothèques, GDTF, dictionnaires et projets sont conservés. Si des fichiers ne peuvent pas être supprimés, Perastage signale l’échec et actualise la taille affichée. Les caches persistants se trouvent dans `cache/`, sous le dossier de données de l’utilisateur, et non près des ressources source.

## Import

**Rider Import** contrôle **Auto patch after import**, les calques automatiques par position ou type de projecteur et les hauteurs, positions et marges LX par défaut. Les champs de distance suivent les unités choisies. Consultez [Créer à partir de texte](create-from-text.md).

## Vue

### Vue 3D

Choisissez la présentation et **Performance → Model detail** :

- **Standard** (par défaut) équilibre détails et performances.
- **Low** simplifie davantage les modèles lourds.
- **High** affiche tous les détails d’origine disponibles.

**Use a simplified proxy while navigating** est indépendant et désactivé par défaut. Il simplifie temporairement les projecteurs non sélectionnés lors d’une navigation rapide, puis restaure le niveau choisi. Les changements s’appliquent au prochain rendu sans rouvrir le projet. La géométrie source, les ressources GDTF, symboles 2D et géométries exportées restent inchangés.

### Sélection et déplacement

Dans les vues, l’inversion du panoramique vertical 2D est désactivée par défaut. Elle agit uniquement sur le panoramique vertical à la souris. Le zoom et le déplacement des objets restent inchangés.

Choisissez les types d’objets qui déplacent leur groupe racine pendant les transformations souris, Console et aimant. Par défaut, les structures groupées déplacent leur groupe ; les projecteurs, supports/palans et objets de scène se déplacent indépendamment. Sélectionner directement un groupe le déplace. Les modifications de table ne touchent que l’objet modifié.

**Show anchor references while moving or inserting elements** affiche les ancrages compatibles de Magnet pendant le déplacement ou l’insertion. Ces guides ne font pas partie de la scène ni de l’export. Changer ces préférences ne modifie pas la hiérarchie du projet et ne le marque pas comme modifié.

### Points de focus

La **Mise au point automatique** cible par défaut les **Projecteurs
conventionnels uniquement**. Elle prend en charge les Pan et Tilt virtuels
et exclut les axes DMX physiques. **Tous les projecteurs compatibles**
inclut les axes physiques. **Désactivé** restaure la représentation
d’origine et conserve les affectations.

La rotation du modèle complet est désactivée par défaut. Elle exige une
direction de faisceau fiable et peut faire pivoter le support. Les limites
physiques restent applicables.

Les **Lignes de focus** peuvent être masquées, limitées à la sélection ou
affichées pour tous les liens visibles. L’ambre indique que le faisceau peut
ne pas atteindre la cible. Les lignes sont des guides de la vue. Les
symboles techniques conservent leur orientation de montage. Les propriétés
de l’objet indiquent le résultat et les angles calculés.

MVR et PSTG conservent les matrices, le GDTF et les références d’origine.
Les autres applications peuvent interpréter les points de focus différemment.

## Interface

### Tableaux

Ouvrez **Préférences → Interface → Tableaux** et choisissez un tableau.
Cochez les colonnes à afficher, modifiez leur ordre avec les boutons de
déplacement et réglez leur largeur en pixels logiques. L’aperçu indique les
en-têtes visibles. Gardez au moins une colonne visible. Le nom des calques reste affiché.

Le sélecteur au-dessus du tableau applique immédiatement un profil.
L’engrenage permet de configurer les colonnes, enregistrer ou gérer des
profils et rétablir les réglages par défaut. **Par défaut** restaure la
disposition initiale. **Toutes** affiche chaque colonne et **Essentiel**
propose une présentation compacte.

Vous pouvez enregistrer cinq profils nommés par tableau. Les modifications
créent une disposition **Personnalisé**. Mettez à jour le profil pour
l’écraser ou enregistrez une copie. Changer de profil remplace la disposition
de travail. La réinitialisation conserve les profils enregistrés. Les
préférences restent disponibles d’un projet à l’autre. L’impression et
l’export CSV gardent leur sélection, y compris les colonnes masquées.

### Impression des tableaux et export CSV

Dans **Fichier → Imprimer le tableau** ou **Exporter CSV**, le tableau actif est coché. Pour un seul tableau, choisissez et ordonnez les colonnes. Avec plusieurs tableaux, toutes les lignes, même masquées dans la vue, et toutes les colonnes exportables sont incluses. **Tout sélectionner** inclut les sept tableaux. Chacun commence sur une nouvelle page. Pour plusieurs CSV, choisissez un dossier et vérifiez les fichiers à remplacer. Chaque tableau produit un fichier UTF-8 séparé par des virgules.

## Formats

### Ressources GDTF

Les préférences GDTF gèrent les identifiants Share. Perastage stocke automatiquement les symboles Top/Front/Side/Bottom du projecteur dans PSTG. Enregistrez le projet pour conserver les symboles générés et remplacements utilisateur ; ils ne deviennent pas des ressources GDTF ou MVR. Le Fixture Editor inspecte les SVG d’origine par Model et conserve leurs octets et décalages. Les modifications explicites de propriétés physiques restent disponibles.

### Import / export MVR

**Fermer automatiquement la fenêtre de téléchargement GDTF à la fin** est désactivé par défaut, y compris pour les installations existantes. La file conserve les états, couleurs, progression et résumé finaux jusqu’au clic sur **OK** ou à la fermeture de la fenêtre ; l’importation continue ensuite. Activez cette option pour continuer automatiquement. Pendant les téléchargements, **Annuler** ou le bouton de fermeture demande l’annulation : les téléchargements terminés sont conservés et les autres appareils utilisent les solutions de repli existantes. Ce réglage est conservé après redémarrage et est indépendant des identifiants GDTF Share.

**Truss geometry export mode** propose :

- **Standard MVR representation** (par défaut) : conserver les références de symboles importées si possible.
- **Direct Geometry3D for truss symbols:** développer ces références pour les applications nécessitant une géométrie directe.

Les deux produisent un MVR compatible 1.6. L’enregistrement du projet conserve la représentation standard. Les choix d’import sont décrits dans [Ouvrir des fichiers MVR](opening-mvr-files.md).

L’exportation normale utilise toujours le MVR canonique, identique à `scene.mvr` du PSTG pour le même état de scène. Pour créer un fichier alternatif, activez **Utiliser l’exportation de compatibilité pour ce fichier** dans la boîte de dialogue d’exportation et choisissez la représentation. La préférence enregistrée suggère ce choix ; elle n’active pas automatiquement la compatibilité. Geometry3D direct développe les références Symbol/Symdef des structures sans modifier la scène du projet ni ses identifiants.
