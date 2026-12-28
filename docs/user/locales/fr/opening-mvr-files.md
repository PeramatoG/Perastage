# Ouvrir des fichiers MVR

Après import MVR, **Détails** affiche les messages du rapport regroupés par code. Vous pouvez continuer si les problèmes sont récupérables. Une erreur fatale arrête l’import et préserve la scène précédente. Les calques homonymes se distinguent par leur UUID.

Si un profil manque, un cube provisoire peut conserver la référence, le mode et les adresses. Son empreinte DMX reste inconnue. Vérifiez les modes en attente dans la file de téléchargement avant de patcher.

## Ouvrir ou importer

Utilisez **File → Import MVR...** et choisissez :

- **Open as new project** pour remplacer la scène après les vérifications habituelles du projet non enregistré.
- **Merge into current project** pour ajouter du contenu tout en conservant votre travail.

Ouvrir directement un `.mvr` au démarrage ou par une association de fichiers prise en charge le charge comme nouveau projet. Annuler le choix d’import laisse le projet actuel inchangé.

Vérifiez la scène importée en [2D/3D](views.md) et dans les tables Fixtures, Trusses, Supports et Objects. Utilisez l’[Inspecteur](inspector.md) pour examiner une archive sans l’importer.

## Glisser-déposer dans une vue de scène

Glissez les fichiers du gestionnaire de fichiers vers la **vue 2D** ou la **vue 3D**.

- **3DS / GLB / OBJ** Déposez les modèles séparément des autres fichiers. Confirmez chaque placement dans la vue cible. Le projet copie les ressources locales et convertit OBJ en GLB. Gardez les dépendances dans le dossier du modèle.
- **TXT / PDF** Déposez un seul fichier pour le vérifier et le modifier dans Créer à partir de texte. Seul Appliquer crée les objets. Un PDF numérisé doit contenir du texte extractible.
- **GDTF** ouvre **Ajouter un projecteur** avec le placement continu activé. Confirmez les paramètres puis cliquez dans la vue qui a reçu le fichier pour placer chaque projecteur. Appuyez sur Échap ou faites un clic droit pour terminer et retirer l’aperçu en cours. Désactivez le placement continu pour saisir une quantité fixe. Le projet conserve une copie de la définition.
- **MVR** propose d’ouvrir un nouveau projet ou de fusionner le fichier avec le projet actuel. Les objets importés conservent leurs coordonnées.
- **PSTG** ouvre le projet et propose d’enregistrer les changements en cours.

Déposez un seul fichier de projet ou plusieurs GDTF. Après chaque GDTF, choisissez de passer au suivant ou d’annuler le reste. Les projecteurs déjà placés restent dans la scène. Terminez tout placement en cours avant un autre dépôt.
Les propriétés affichent la géométrie des cotes et les distances mesurées au millimètre près. Les pieds décimaux sont approximatifs. Sélectionnez un seul écran vidéo modifiable et ajustez sa largeur, sa hauteur ou sa profondeur dans Géométrie sans le déplacer.

## Conflits de fusion

En cas de collision d’UUID, choisissez de créer de nouveaux UUID pour les objets entrants (choix par défaut, conservant les deux scènes), de remplacer les objets correspondants du projet ou d’ignorer les objets entrants en conflit.

Si un nom de type de projecteur désigne une définition ou un mode GDTF différent, choisissez la définition du projet actuel, conservez la définition importée sous un type renommé, ou annulez la fusion. Une fusion annulée ou échouée restaure le projet actuel.

Les doublons d’adresses DMX produisent des avertissements non bloquants dans la Console. Vérifiez et corrigez le patch après la fusion.

## Ressources et stockage du projet

Les GDTF, symboles et modèles importés sont conservés avec les ressources du projet afin de rester accessibles après enregistrement et réouverture. Vérifiez les profils et modes manquants avant l’export ; consultez [Téléchargement GDTF](gdtf-download.md) et [Dépannage](troubleshooting.md).

Enregistrez le travail en cours en `.pstg`, qui conserve le contexte Perastage, les mises en page et les symboles du projet. MVR est le format d’échange. Perastage stocke ses métadonnées d’échange dans un UserData propre à l’application et conforme au standard ; d’autres applications peuvent ne pas les conserver.

Les valeurs importées de FixtureID, FixtureIDNumeric et UnitNumber sont conservées pour les fixtures, structures, supports et objets de scène pris en charge, y compris les zéros, doublons et la présence facultative de UnitNumber. La copie et la fusion ne renumérotent pas implicitement ces identifiants. Les valeurs dépassant la plage entière prise en charge bloquent l’enregistrement et l’exportation ; conservez le fichier source. Les modifications explicites de numérotation restent possibles.

## Exporter MVR

1. Choisissez **File → Export MVR...**.
2. Choisissez une destination ; le nom proposé utilise celui du projet s’il est disponible.
3. Exportez et vérifiez le résultat dans l’application destinataire.

Les [Préférences](preferences.md#import--export-mvr) proposent une option de compatibilité pour la géométrie des structures. Les symboles du projet enregistrés dans PSTG ne sont pas exportés vers MVR ni intégrés aux GDTF.

L’exportation normale utilise toujours le MVR canonique, identique à `scene.mvr` du PSTG pour le même état de scène. Pour créer un fichier alternatif, activez **Utiliser l’exportation de compatibilité pour ce fichier** dans la boîte de dialogue d’exportation et choisissez la représentation. La préférence enregistrée suggère ce choix ; elle n’active pas automatiquement la compatibilité. Geometry3D direct développe les références Symbol/Symdef des structures sans modifier la scène du projet ni ses identifiants.


## Récupération du projet

Si l’enregistrement normal échoue, Perastage tente de sauvegarder votre
travail dans un fichier `.recovery.pstg` distinct et affiche son chemin complet.
Le projet précédent reste intact et la session reste non enregistrée. Ouvrez
le fichier avec **Fichier → Ouvrir**, puis utilisez **Enregistrer sous** pour
créer un projet normal après avoir résolu le problème. Si une ressource
manquait déjà, retrouvez le fichier original et rétablissez son lien.

Si l’enregistrement indique que la scène a été réparée, rouvrez le projet
enregistré pour travailler sur la scène réparée. Le journal de diagnostic
détaille les réparations.

Après l’import, vous pouvez travailler dans la scène en gardant le bilan ouvert. Cliquez sur **Détails** pour lire les messages de chaque groupe. Les erreurs graves interrompent l’import et préservent la scène précédente.
