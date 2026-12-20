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

La référence et le plan utilisent deux groupes d’icônes exclusifs, avec une option active dans chaque groupe. Survolez une icône pour afficher son aide. En 2D, le plan suit automatiquement la vue : **XY** pour Dessus, **XZ** pour Face et **YZ** pour Côté. En 3D, les boutons **XY/XZ/YZ** partagent le plan entre alignement et déplacement des sélections. Les vues standard actualisent le plan ; orbiter en perspective le conserve. Le plan initial est XY. L’alignement conserve la troisième coordonnée, la rotation et l’échelle ; la vue de côté inverse Y. Le verrouillage des axes choisit une direction dans le plan ; les axes locaux sont projetés sur celui-ci. Le déplacement libre utilise le plan passant par la sélection. Si le plan est vu par la tranche, changez de vue ou orbitez. Magnet est une exception : l’accrochage peut sortir du plan pour atteindre un élément proche. Le placement continu et la distribution conservent leur comportement. Les groupes suivent les préférences de déplacement ; leurs descendants sélectionnés ne sont jamais déplacés deux fois.

Un alignement modifié crée une étape Annuler ; le répéter sans changement ne crée pas d’historique. En mode limites géométriques, une géométrie physique manquante annule toute l’opération ; les diagnostics identifient l’UUID/la ressource. Les palans fictifs sans géométrie physique ne peuvent pas être alignés par étendue. L’alignement Layout n’est pas inclus.

Choisissez **Aligner selon les limites géométriques** (par défaut) pour les bords et centres physiques, ou **Aligner selon les points d’insertion** pour les origines mondiales. Ces deux icônes sont exclusives et fonctionnent avec toutes les références et tous les plans. Avec une référence Premier/Dernier et les points, Gauche/Droite/Centrer horizontalement alignent la même coordonnée horizontale ; Haut/Bas/Centrer verticalement, la verticale. Étendue utilise le minimum/maximum des points ou leur milieu pour centrer. Un groupe utilise sa propre origine mondiale et déplace ensemble ses descendants. Ce mode ne nécessite aucune géométrie et constitue un choix explicite, jamais un remplacement automatique des limites manquantes.

## Cotes persistantes

L’**Outil de cotation** se trouve à côté des outils de mesure. Le bouton principal réutilise le dernier type. La flèche et **Outils → Cotes** proposent les types horizontal, vertical et aligné, la gestion des cotes et la conversion d’une mesure validée. Cliquez sur les deux extrémités, ajustez le décalage puis cliquez pour confirmer. Maintenez Ctrl pour accrocher le centre d’un objet. Échap annule l’opération.

La table inclut les cotes masquées. Lorsque cet onglet est actif ou que les actions intertables sont activées, les cotes sont sélectionnables en 2D et en 3D. Glissez les poignées en 2D ou modifiez les coordonnées dans les propriétés de l’objet. La modification de la distance déplace le second point dans le plan de mesure.

Les nouvelles cotes sont créées dans **Sans calque**. Affectez-les à un calque dans la table ou dans les propriétés. Les calques verrouillés empêchent les modifications. Gérez la visibilité séparément en 2D, en 3D et dans chaque fenêtre de mise en page. Les cotes visibles sont incluses dans les PDF vectoriels. Le PSTG enregistre les cotes et l’échange MVR les omet.

## Étiquettes dynamiques des projecteurs

Dans l’éditeur, choisissez le projet ou la sélection et la vue de dessus, de face, de côté ou de dessous. Cochez un champ et sélectionnez sa ligne pour régler la police, le contour et la position. Faites-le glisser dans l’aperçu. Les nouveaux champs sont masqués par défaut et les valeurs manquantes sont omises.

Les champs comprennent le nom, l’ID numérique, l’ID MVR original, le numéro d’unité, le type, le fabricant, la catégorie, l’adresse, le mode et l’empreinte du premier bloc DMX, le calque, la classe, le groupe direct, la position, le point de focus, la fonction, le filtre de couleur, le poids et la puissance. Modifiez la fonction dans Propriétés ou dans la colonne facultative des projecteurs. Le filtre indique la couleur MVR hexadécimale, indépendante de la couleur du plan, sans référence de gélatine.

Dans une mise en page, le profil remplace les réglages du projet, puis viennent la vue et le projecteur de cette vue. Les nouveaux champs nécessitent la version 5 du format de présentation.

Faites un clic droit sur un projecteur dans la vue 2D, 3D ou le tableau pour modifier les étiquettes. Entrée valide le nombre sans fermer la fenêtre. Chaque champ pivote autour de son ancrage en degrés positifs dans le sens antihoraire. Le zoom automatique inclut tous les textes. La molette et le déplacement avec le bouton central le désactivent sans modifier les positions. Utilisez **Ajuster la vue** une fois ou réactivez **Zoom automatique**.
