# Vues

Utilisez la 3D pour vérifier les relations spatiales et orientations, et la 2D pour les plans, positions et lisibilité. Affichez les volets masqués depuis **View**.

## Navigateur de scène

Ouvrez **Affichage → Navigateur de scène** pour afficher le panneau ancrable.
**Calques** conserve les réglages de visibilité et le calque actif. **Classes**,
**Groupes** et **Positions** disposent d'une recherche et d'un menu **Actions**.
La recherche filtre les lignes du panneau en conservant les parents des
résultats dans l'arbre des groupes.

Chaque onglet propose des icônes pour ajouter, renommer, supprimer et ouvrir **Actions**. Dans Groupes, le bouton de suppression dissocie le groupe et conserve les objets. Choisissez **Afficher les membres...** pour consulter les noms, types et UUID. Le résumé d’un groupe inclut les membres des groupes imbriqués.

Utilisez **Attribuer la sélection de scène** pour attribuer une classe ou une
position d'accroche MVR. Choisissez **Sans classe** ou **Non attribué** pour
effacer la relation. **Sélectionner les membres** remplace la sélection de
scène par les membres modifiables. Vérifiez l'UUID de la définition lorsque
des noms se répètent. Réattribuez ou détachez les membres avant de supprimer
une définition. Les références MVR conservées peuvent empêcher la suppression.
Dans les vues de données, le préréglage **Organisation** affiche **Classe** et
**Groupe parent**. Double-cliquez sur **Classe** ou **Position d’accroche** pour
attribuer par UUID. **Groupe parent** affiche le parent direct.

Le menu des groupes distingue le groupe, ses enfants directs et ses objets
descendants. **Dissocier** conserve la position des objets et rattache le
contenu au parent du groupe. **Retirer la sélection de scène des groupes**
replace les objets au niveau de leur calque, aux mêmes coordonnées dans la
scène. Les opérations sur les groupes conservent le calque des objets.

Le rigging calcule les totaux séparément pour chaque UUID de position.
Les données anciennes ambiguës rendent les totaux concernés indisponibles.
Les charges automatiques et manuelles sont conservées. Utilisez
**Résoudre le poids supplémentaire…** pour attribuer un ancien poids à une
position.

Dans Calques, **Sans calque** reste en tête. Le menu d’actions permet d’**Afficher tous les calques** ou de **Masquer tous les calques**, y compris Sans calque. Les deux actions peuvent être annulées.

Utilisez **Afficher toute la scène** dans n’importe quel onglet du Navigateur pour effacer aussi le filtre par type de projecteur du Récapitulatif. **Masquer toute la scène** masque tous les calques.

Utilisez l’œil de la colonne **Visible** pour afficher ou masquer un calque. Utilisez le cadenas de la colonne **Modifiable** pour le verrouiller ou le déverrouiller. Le nom est grisé lorsque le calque est masqué ou verrouillé. Ces commandes sont aussi dans le menu contextuel du calque.

Les onglets Calques, Classes et Positions proposent les commandes **Visible** et **Modifiable** pour les définitions réelles. Le menu permet aussi d’agir sur tout l’onglet ou toute la scène. Afficher toute la scène efface le filtre des types de projecteurs du résumé. Déverrouiller la scène conserve sa visibilité. Les filtres des vues interactives sont indépendants de ceux des mises en page.

Visible et Modifiable sont les deux premières colonnes par défaut dans Calques, Classes et Positions. L’œil dans **Résumé – Projecteurs** contrôle la visibilité par type. Les objets visibles verrouillés restent sélectionnables et consultables. Leur outil de déplacement est masqué et leurs coordonnées sont en lecture seule dans Position Tool.

Dans Groupes, l’œil et le cadenas près des détails modifient les réglages propres au groupe sélectionné. Les détails indiquent les restrictions héritées. Les lignes comme **Sans classe** et **Non attribué** laissent les cellules d’accès vides.

## Naviguer et vérifier

En 3D, glissez pour orbiter, Maj-glissez ou glissez avec le bouton central pour déplacer la caméra, et utilisez la molette pour zoomer. Le clic droit puis **Render style** change la présentation, notamment les couleurs par type, calque ou univers.

En 2D, glissez dans l’espace vide pour déplacer la vue et utilisez la molette pour zoomer. Sélectionnez des éléments pour vérifier leurs lignes dans Fixtures, Trusses, Supports et Objects. Double-cliquez une cellule d’une sélection multiple pour modifier la colonne des lignes sélectionnées.

## Outil de position

Ouvrez **View → Position Tool** dans l’espace de travail 2D ou 3D. Le même panneau peut être ancré, flottant, redimensionné ou masqué ; sa position et sa visibilité sont enregistrées avec l’espace de travail. Sans sélection, les champs sont désactivés.

Les champs X, Y et Z partagent une seule ligne de largeur flexible dans un panneau de hauteur réduite.

Le panneau apparaît par défaut sous Summary dans la colonne droite en 2D et 3D. Les flèches de chaque axe déplacent chaque cible effective de 1 mm par clic en métrique ou de 0,01 pied en impérial, en conservant les différences et la précision enregistrée. Chaque clic peut être annulé.

X, Y et Z sont les coordonnées absolues du point d’insertion dans le monde. Modifiez un champ puis appuyez sur Entrée ou quittez le champ pour appliquer la valeur ; les autres axes, la rotation et l’échelle sont conservés. Échap annule la modification en cours. Chaque modification validée constitue une étape d’annulation. Une saisie vide ou incorrecte ne déplace rien.

Pour une sélection multiple, les coordonnées communes sont affichées et les coordonnées différentes restent vides. Une valeur saisie affecte cette coordonnée absolue à chaque cible effective séparément. Les enfants groupés suivent les préférences de **Selection & Movement**.

De petits carrés rouges indiquent les points d’insertion effectifs dans les vues Dessus, Dessous, Face et Côté du visualiseur 2D interactif. Leur taille à l’écran reste constante et ils sont exclus des captures, des mises en page imprimées et des exports. Aucun indicateur n’est affiché en 3D.

Les unités suivent **Preferences → Units** : mètres avec trois décimales ou format impérial existant en pieds. Les suffixes d’unité et la saisie en pieds/pouces sont acceptés. L’arrondi d’affichage ne modifie pas les positions enregistrées.

## Déplacer et sélectionner

- **Drag Move** active le glissement des sélections avec le bouton gauche ; il est désactivé par défaut.
- **Axis Lock** contraint le déplacement. Le désactiver permet un déplacement libre en 2D ou dans un plan face à la caméra en 3D.
- **Local Axes** change les axes de transformation de la vue.
- **Magnet** accroche les ancrages compatibles pendant le déplacement ou l’insertion.
- En 3D, le survol et le clic ciblent par défaut la catégorie de la table active. Dans la table des projecteurs, une poutre qui croise un projecteur à l’écran ne bloque plus sa sélection.
- **Cross-table Actions** permet de cibler des types d’objets hors de la table active ; il est désactivé par défaut.

Le déplacement groupé suit les [préférences de sélection et déplacement](preferences.md#sélection-et-déplacement). Vérifiez la position finale dans les deux vues et utilisez Undo si nécessaire.

Consultez [Raccourcis et barre de commandes](shortcuts-and-command-bar.md) pour les entrées clavier, souris et Console. Pour les pages imprimables, utilisez [Mises en page et PDF](layouts.md).

## Aligner les objets de scène

Utilisez la barre **Alignement** dans l’espace 2D ou 3D. Sélectionnez au moins deux cibles effectives dans les vues ou les tableaux. Choisissez **Étendue**, **Premier sélectionné** ou **Dernier sélectionné**, puis **Aligner en haut**, **Aligner en bas**, **Aligner à gauche**, **Aligner à droite**, **Centrer horizontalement** ou **Centrer verticalement**. La référence premier/dernier suit l’ordre de sélection entre types et reste fixe. Retirer puis sélectionner à nouveau un objet le place en dernier. Les ajouts groupés suivent l’ordre stable des UUID ; trier les tableaux conserve l’ordre précédent.

En 2D, X, Y et Z indiquent le plan de la vue (XY dessus, XZ face, YZ côté). En 3D, cochez un axe pour suivre une droite ou deux pour suivre un plan. Avec zéro ou trois axes, désactivez le verrouillage des axes pour déplacer librement dans le plan de l’écran. L’aimant respecte les contraintes. Si le plan est vu de profil, faites pivoter la vue. L’alignement conserve la troisième coordonnée, la rotation et l’échelle. Sans paire d’axes, il utilise le dernier plan actif, XY au départ. Les vues standard peuvent le modifier. Le panoramique utilise la profondeur sous le pointeur au départ ou celle de la cible sur le fond.

Un alignement modifié crée une étape Annuler ; le répéter sans changement ne crée pas d’historique. En mode limites géométriques, une géométrie physique manquante annule toute l’opération ; les diagnostics identifient l’UUID/la ressource. Les palans fictifs sans géométrie physique ne peuvent pas être alignés par étendue. L’alignement Layout n’est pas inclus.

Choisissez **Aligner selon les limites géométriques** (par défaut) pour les bords et centres physiques, ou **Aligner selon les points d’insertion** pour les origines mondiales. Ces deux icônes sont exclusives et fonctionnent avec toutes les références et tous les plans. Avec une référence Premier/Dernier et les points, Gauche/Droite/Centrer horizontalement alignent la même coordonnée horizontale ; Haut/Bas/Centrer verticalement, la verticale. Étendue utilise le minimum/maximum des points ou leur milieu pour centrer. Un groupe utilise sa propre origine mondiale et déplace ensemble ses descendants. Ce mode ne nécessite aucune géométrie et constitue un choix explicite, jamais un remplacement automatique des limites manquantes.

## Cotes persistantes

L’**Outil de cotation** se trouve à côté des outils de mesure. Le bouton principal réutilise le dernier type. La flèche et **Outils → Cotes** proposent les types horizontal, vertical et aligné, la gestion des cotes et la conversion d’une mesure validée. Cliquez sur les deux extrémités, ajustez le décalage puis cliquez pour confirmer. Maintenez Ctrl pour accrocher le centre d’un objet. Échap annule l’opération.

La table inclut les cotes masquées. Lorsque cet onglet est actif ou que les actions intertables sont activées, les cotes sont sélectionnables en 2D et en 3D. Glissez les poignées en 2D ou modifiez les coordonnées dans les propriétés de l’objet. La modification de la distance déplace le second point dans le plan de mesure.

Les nouvelles cotes sont créées sur le calque actif. Affectez-les à un calque dans la table ou dans les propriétés. Les calques verrouillés empêchent les modifications. Gérez la visibilité séparément en 2D, en 3D et dans chaque fenêtre de mise en page. Les cotes visibles sont incluses dans les PDF vectoriels. Le PSTG enregistre les cotes et l’échange MVR les omet.

## Étiquettes dynamiques des projecteurs

Dans l’éditeur, choisissez le projet ou la sélection et la vue de dessus, de face, de côté ou de dessous. Cochez un champ et sélectionnez sa ligne pour régler la police, le contour et la position. Faites-le glisser dans l’aperçu. Les nouveaux champs sont masqués par défaut et les valeurs manquantes sont omises.

Les champs comprennent le nom, l’ID numérique, l’ID MVR original, le numéro d’unité, le type, le fabricant, la catégorie, l’adresse, le mode et l’empreinte du premier bloc DMX, le calque, la classe, le groupe direct, la position, le point de focus, la fonction, le filtre de couleur, le poids et la puissance. Modifiez la fonction dans Propriétés ou dans la colonne facultative des projecteurs. Le filtre indique la couleur MVR hexadécimale, indépendante de la couleur du plan, sans référence de gélatine.

Dans une mise en page, le profil remplace les réglages du projet, puis viennent la vue et le projecteur de cette vue. Les nouveaux champs nécessitent la version 5 du format de présentation.

Faites un clic droit sur un projecteur dans la vue 2D, 3D ou le tableau pour modifier les étiquettes. Entrée valide le nombre sans fermer la fenêtre. Chaque champ pivote autour de son ancrage en degrés positifs dans le sens antihoraire. Le zoom automatique inclut tous les textes. La molette et le déplacement avec le bouton central le désactivent sans modifier les positions. Utilisez **Ajuster la vue** une fois ou réactivez **Zoom automatique**.

## Placer et modifier

Dans **Calques**, double-cliquez dans la colonne du calque actif. La coche verte indique la destination des nouveaux objets et des cotes. La sélection des lignes ne la change pas. Ctrl/Cmd ou Maj permet de sélectionner plusieurs calques. Leur suppression inclut leur contenu et s’annule en une seule fois.

Pendant le placement, saisissez les coordonnées absolues dans les unités courantes, par exemple `-6,5; 3; 12`, puis appuyez sur Entrée pour ignorer l’accrochage. Échap efface le champ ou annule s’il est vide. Double-cliquez sur un appareil pour changer son nom, son calque, son ID et son adresse. Activez une cellule pour modifier les lignes sélectionnées. Un objet protégé bloque la modification collective.

Dans **Points de focus**, activez le déplacement par glissement pour déplacer un repère déverrouillé. Affectez le point aux appareils dans **Propriétés de l’objet → Organisation**. Dans **Vidéo**, choisissez un écran paramétrique pour régler largeur, hauteur et profondeur dans les propriétés. Les sources sont enregistrées sans lecture vidéo. Certains appareils importés sont en lecture seule.
