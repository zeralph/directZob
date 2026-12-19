# Migration de l'éditeur C# vers wxWidgets

## Périmètre et méthode

Inventaire établi par lecture du code le 1er décembre 2026 et actualisé après
les tests P0 et P1. La comparaison
couvre l'interface WinForms de [`DirectZobEditor/`](../DirectZobEditor/), ses
wrappers C++/CLI dans [`DirectZobEngine/Wrappers/`](../DirectZobEngine/Wrappers/)
et l'éditeur [`DirectZobEditorWx/`](../DirectZobEditorWx/). Les contrôles et
leurs gestionnaires ont été examinés : un bouton affiché ne suffit pas à
considérer la fonctionnalité comme implémentée.

Il s'agit d'une **analyse statique**, pas d'une validation d'exécution ou
d'une garantie d'exhaustivité des comportements historiques. L'éditeur C#
n'a pas été lancé ; le lancement de l'éditeur wxWidgets sur macOS ne valide pas
les workflows ci-dessous. Les wrappers historiques ne sont pas nécessairement
compatibles avec le moteur actuel : par exemple, leur appel à `SetVisible`
utilise un seul argument alors que la déclaration actuelle en demande deux.
Les cases ne seront cochées qu'après implémentation et validation sur macOS et
Linux. Windows n'est pas inclus dans le périmètre de validation actuel.

Statuts utilisés :

- **Absent** : aucun parcours équivalent identifié dans wxWidgets.
- **Partiel** : des éléments existent mais un comportement ou une étape manque.
- **À vérifier** : du code existe, mais son équivalence ou son fonctionnement
  ne peut pas être établi par la seule lecture.
- **Ancien éditeur incomplet** : l'interface ou le squelette existe côté C#,
  mais le code examiné ne démontre pas une fonctionnalité complète. Ne pas
  interpréter cela comme une régression prouvée.

## Écarts à reprendre

### Scènes et ressources

- [ ] **Partiel — ouvrir et sauvegarder une scène.** C# propose les filtres
  `.xml` et `.dzs`, initialise les dialogues dans le workspace, maintient le
  titre et le chemin, et propose une sauvegarde rapide ou sous un autre nom.
  wxWidgets propose nouveau/ouvrir/sauvegarder/sauvegarder sous, mais les
  dialogues ne proposent que `.dzs`. La sauvegarde normalise désormais le chemin,
  signale un échec et conserve la cible précédente de sauvegarde rapide ; ces
  cas sont testés sur macOS. La copie des ressources vers un autre dossier reste
  à implémenter : elle doit inclure les ressources directes et les dépendances
  OBJ/MTL/textures, demander confirmation avant écrasement et bloquer
  explicitement les formats à dépendances non pris en charge. En attendant,
  l'éditeur refuse ce changement de dossier si la scène référence des ressources.
  Vérifier l'écrasement, le workspace et les dialogues sur macOS et Linux.
  Sources : [C#](../DirectZobEditor/DirectZobEditorForm.cs#L303),
  [wxWidgets](../DirectZobEditorWx/MainWindowInterface.cpp#L620),
  [sauvegarde moteur](../DirectZobEngine/SceneLoader.cpp#L383).

- [ ] **Absent — importer un sprite depuis une image.** Le parcours C# choisit
  une image, crée un objet et appelle `LoadSprite`. Dans wxWidgets,
  `OnMenuAddSprite` et `LoadSprite` sont vides malgré l'entrée de menu. Reprendre
  la création, le chargement, l'actualisation de l'arbre et la persistance.
  Sources : [C#](../DirectZobEditor/DirectZobEditorForm.cs#L426),
  [menu wxWidgets](../DirectZobEditorWx/MainWindowInterface.cpp#L759),
  [gestionnaire wxWidgets](../DirectZobEditorWx/ZobEditorManager.cpp#L939).

- [ ] **Partiel — importer un asset `.dza`.** Les deux éditeurs appellent le
  chargeur d'assets ; wxWidgets choisit aussi le parent sélectionné, mais ajoute
  un séparateur Windows au répertoire. Vérifier la résolution des ressources et
  le résultat avec et sans sélection sur macOS et Linux.
  Sources : [C#](../DirectZobEditor/DirectZobEditorForm.cs#L947),
  [wxWidgets](../DirectZobEditorWx/ZobEditorManager.cpp#L904).

- [ ] **Partiel — exporter un objet en asset `.dza`.** Les deux éditeurs
  appellent `SaveAsAsset`, mais wxWidgets construit le nom complet avec `\\`.
  Vérifier la sélection, la confirmation d'écrasement et la réimportation
  multiplateforme.
  Sources : [C++/CLI](../DirectZobEngine/Wrappers/ZobObjectManagerWrapper.cpp#L128),
  [wxWidgets](../DirectZobEditorWx/ZobEditorManager.cpp#L943).

### Hiérarchie et composants

- [ ] **Partiel — supprimer l'objet sélectionné.** Le menu wxWidgets supprime
  désormais le sous-arbre sélectionné, protège la racine et nettoie la sélection
  et l'inspecteur. Un test d'interface macOS couvre aussi la suppression
  externe d'un parent ; le parcours a été vérifié visuellement sur macOS et
  reste à valider sous Linux.
  Sources : [C++/CLI](../DirectZobEngine/Wrappers/ZobObjectManagerWrapper.cpp#L111),
  [wxWidgets](../DirectZobEditorWx/MainWindowInterface.cpp#L719).

- [ ] **Partiel — ajouter et initialiser un composant.** Les deux menus utilisent
  la fabrique ; le wrapper C# appelle ensuite `Init(NULL)`, contrairement à
  `ZobEditorManager::AddComponent`. Vérifier chaque type, notamment les formes
  physiques, et actualiser l'inspecteur sans double initialisation.
  Sources : [C++/CLI](../DirectZobEngine/Wrappers/ZobObjectManagerWrapper.cpp#L180),
  [wxWidgets](../DirectZobEditorWx/ZobEditorManager.cpp#L84),
  [fabrique](../DirectZobEngine/Components/ZobComponentFactory.cpp#L118).

- [ ] **Partiel — menu contextuel sur le bon objet et désélection.** En C#, le
  clic droit sélectionne l'objet avant d'afficher le menu, et une sélection
  nulle est acceptée. Dans wxWidgets, le clic droit synchronise désormais
  l'objet ciblé avec le gestionnaire et la désélection vide l'inspecteur et
  masque les gizmos. Le parcours a été vérifié visuellement sur macOS ; il
  reste à valider sous Linux.
  Sources : [C++/CLI](../DirectZobEngine/Wrappers/ZobObjectManagerWrapper.cpp#L304),
  [clic droit wxWidgets](../DirectZobEditorWx/MainWindowInterface.cpp#L691),
  [sélection wxWidgets](../DirectZobEditorWx/ZobEditorManager.cpp#L686).

- [ ] **Partiel — retour visuel de la hiérarchie.** L'ancien arbre affecte des
  icônes selon le type et grise les objets masqués ; le nouvel arbre distingue
  les objets de l'éditeur mais ne reproduit pas ces indicateurs pour les objets
  de scène. Vérifier également que renommer, masquer et modifier un objet
  actualise l'arbre sans perdre inutilement son état.
  Sources : [C++/CLI](../DirectZobEngine/Wrappers/ZobObjectManagerWrapper.cpp#L216),
  [actualisation C++/CLI](../DirectZobEngine/Wrappers/ZobObjectManagerWrapper.cpp#L365),
  [wxWidgets](../DirectZobEditorWx/MainWindowInterface.cpp#L325).

- [ ] **À vérifier — création, duplication, visibilité et changement de parent.**
  Les deux éditeurs possèdent ces parcours, mais leur équivalence n'est pas
  démontrée : notamment, C# appelle `SetVisible` sans second argument alors que
  wxWidgets passe `false` ; l'appel C++/CLI ne correspond plus à la déclaration
  actuelle du moteur. Comparer l'effet attendu sur les descendants, la
  sélection, les identifiants, les composants et le comportement de l'arbre.
  Sources : [C++/CLI](../DirectZobEngine/Wrappers/ZobObjectManagerWrapper.cpp#L61),
  [glisser-déposer wxWidgets](../DirectZobEditorWx/MainWindowInterface.cpp#L350),
  [actions wxWidgets](../DirectZobEditorWx/ZobEditorManager.cpp#L932).

### Inspecteurs et propriétés

- [ ] **En cours — annuler et rétablir les modifications.** Un historique
  provisoire couvre les propriétés de l'inspecteur, avec leurs callbacks, et
  propose les raccourcis Ctrl-Z/Ctrl-Y ainsi que Cmd-Z/Cmd-Maj-Z. Il est limité
  à 100 actions et à un budget de 64 Mio pour les entrées et leurs allocations
  de chaînes et de tableaux (hors frais internes de l'allocateur). Les actions non prises en
  charge effacent actuellement l'historique avec avertissement. La translation
  et la rotation par gizmo sont enregistrées par glissement ; les transformations
  de l'inspecteur et du gizmo conservent position, quaternion et échelle. Les
  tests macOS couvrent leurs enchaînements, une interruption de glissement ainsi
  qu'une rotation, un reparentage et un redo de visibilité après Play/Stop,
  avec deux meshes d'états distincts. Le glissement de gizmo a
  aussi été vérifié visuellement sur macOS. La
  saisie non validée garde l'undo texte natif ; après validation par Entrée,
  le raccourci cible l'historique de scène même si le champ conserve le focus. La
  visibilité et le changement de parent sont enregistrés avec les états des
  meshes, les transformations et l'ordre des enfants concernés ; leur validation
  visuelle sur macOS a été confirmée, mais Linux reste à vérifier. La création
  d'un objet simple est annulable et rétablissable avec son identifiant ; le
  replay refuse un état inattendu, une référence externe ou une collision.
  Les tests macOS couvrent aussi la création après Play/Stop ; le parcours
  a été vérifié visuellement sur macOS, mais Linux reste à valider. La suppression
  d'un objet feuille standard, sans composant ni référence entrante et avec une
  physique statique, est également annulable ; les autres suppressions gardent
  le comportement existant et effacent l'historique avec avertissement. Les
  tests macOS couvrent l'ordre des enfants et une suppression après Play/Stop ;
  le parcours a été vérifié visuellement sur macOS, mais Linux reste à valider.
  La duplication d'un objet feuille standard à physique statique est aussi
  enregistrée ; les tests macOS couvrent son replay après Play/Stop. Les
  duplications avec enfants ou composants effacent encore l'historique ; leur
  prise en charge, les créations avec ressources et les composants restent à
  intégrer. La fidélité générale après Play/Stop reste
  à valider ; ne pas considérer cette étape comme terminée.
  Dans l'éditeur, le raccourci moteur associé à la touche physique W (Z sur
  certains claviers AZERTY) ne bascule plus le wireframe ; F5 reste disponible.
  Sources : [historique](../DirectZobEditorWx/EditorHistory.cpp),
  [interface](../DirectZobEditorWx/MainWindowInterface.cpp),
  [tests éditeur](../DirectZobEngine_unittests/EditorP0.cpp).

  Pour les opérations structurelles, la destruction d'une entité efface les
  références exposées qui la pointent, y compris depuis l'extérieur du
  sous-arbre. Leur restauration doit donc être capturée séparément. Le
  chargement d'asset régénère les identifiants et le snapshot Play/Stop
  reconstruit toute la scène : aucun des deux ne constitue en l'état une
  restauration transactionnelle adaptée à l'historique. Il faut notamment
  préserver les identifiants, les états non sérialisés, l'ordre des enfants et
  les références, et vérifier les échecs sans laisser de reconstruction
  partielle.
  Le snapshot Play/Stop conserve désormais aussi la visibilité individuelle des
  meshes ; ce correctif ne rend pas sa restauration transactionnelle.
  Une fabrique moteur recrée l'objet simple avec son identifiant si celui-ci est
  libre ; les autres opérations structurelles restent à traiter séparément.
  Cas représentatif à prendre en charge : la duplication de `Road` dans
  `_daytona_itl_speedway.dzs` produit cinq enfants avec des meshes OBJ.
  Le test actuel vérifie seulement que la duplication d'un enfant avec mesh
  reste possible et invalide l'historique ; il ne teste pas encore son undo.

  **Reprise de l'undo/redo — tâches restantes**

  1. [ ] Traiter en priorité la duplication de `Road` : capturer et restaurer
     le sous-arbre complet et ses composants mesh, avec les mêmes identifiants,
     la hiérarchie, l'ordre, les transformations exactes, la visibilité, les
     propriétés et les ressources OBJ/MTL/textures. Vérifier également la
     sélection et les actions enregistrées avant et après la duplication.
  2. [ ] Concevoir une restauration structurelle fiable avant de l'étendre aux
     suppressions de sous-arbres, aux créations avec ressources et aux
     composants : préserver les références internes et externes, les états non
     sérialisés et les ressources partagées. Détecter les identifiants occupés,
     ressources manquantes et états inattendus ; signaler les échecs sans perte
     de données ni reconstruction partielle. Ne pas utiliser directement le
     snapshot Play/Stop comme mécanisme transactionnel.
  3. [ ] Couvrir les autres composants et types d'objets, ainsi que les
     suppressions avec références entrantes ou physique non statique. Préciser
     les limites du budget de 100 actions / 64 Mio pour les nouveaux états.
     Tant qu'une action n'est pas prise en charge, conserver un avertissement
     explicite lorsque l'historique est effacé.
  4. [ ] Ajouter des tests ciblés : sous-arbres à plusieurs niveaux, références
     internes et externes, ressources partagées ou manquantes, collision
     d'identifiants, ordre des frères, branchement undo/redo et échec sans
     mutation partielle. Tester aussi les actions avant et après Play/Pause/Stop.
  5. [ ] Valider visuellement la duplication de `Road`, les autres parcours
     structurels et leurs raccourcis sur macOS ; exécuter les tests et valider
     les parcours concernés sous Linux. La duplication d'objet simple n'a pas
     encore reçu de confirmation visuelle. Ne pas considérer l'undo complet
     tant que la fidélité après Play/Stop et ces validations restent ouvertes.

  État de reprise : les évolutions de création, suppression et duplication
  simples, ainsi que la conservation de la visibilité des meshes après Stop,
  complètent le socle initial `e4f2e88`.
  Les derniers tests ciblés moteur et éditeur passent sur macOS ; Linux n'a pas
  été vérifié pour ces changements. La scène voiture a été confirmée après
  les dernières modifications moteur. Demander l'accord avant toute nouvelle
  correction moteur, puis proposer une nouvelle vérification de la voiture.

- [ ] **Partiel — champs entiers `int` et `uint`.** L'ancien inspecteur crée
  des contrôles numériques ; wxWidgets en propose désormais pour ces types. Cela concerne notamment
  `Downscale`, la hauteur et le nombre de rasterizers, les triangles dessinés et
  les statistiques de mesh. Préserver le type, les valeurs, le caractère
  modifiable ou non et les callbacks. Des tests d'interface couvrent les limites
  et valeurs invalides sur macOS ; la validation Linux reste à faire.
  Sources : [C++/CLI](../DirectZobEngine/Wrappers/ZobUserControls/ZobUserControls.cpp#L148),
  [wxWidgets](../DirectZobEditorWx/Inspector.cpp#L210),
  [exemples moteur](../DirectZobEngine/Rendering/Engine.cpp#L213).

- [ ] **Partiel — références vers les entités.** L'ancien contrôle affiche le
  nom et ouvre une liste filtrée par type ; ses boutons de sélection ne sont
  toutefois pas reliés dans le code examiné. wxWidgets propose maintenant les
  entités compatibles, avec une
  option de désélection et un contrôle de type avant affectation. Le parcours
  a été testé automatiquement et visuellement sur macOS ; la validation Linux
  reste à faire, sans supposer que le parcours C# était complet.
  Sources : [C++/CLI](../DirectZobEngine/Wrappers/ZobUserControls/ZobUserControls.cpp#L866),
  [wxWidgets](../DirectZobEditorWx/ZobControls.cpp#L420),
  [références voiture](../DirectZobEngine/Components/ZobComponentCar.cpp#L46).

- [ ] **Partiel — choisir, afficher et effacer un chemin de ressource.** C#
  propose un choix filtré et un bouton de remise à zéro ; wxWidgets propose un
  choix mais pas de remise à zéro et construit le répertoire avec `\\`.
  Vérifier les chemins relatifs/absolus, le texte affiché, les callbacks et les
  formats acceptés pour mesh, image, XML et asset.
  Sources : [C++/CLI](../DirectZobEngine/Wrappers/ZobUserControls/ZobUserControls.cpp#L270),
  [wxWidgets](../DirectZobEditorWx/ZobControls.cpp#L450).

- [ ] **Partiel — respect du mode lecture seule et des callbacks.** Les
  contrôles C# utilisent notamment `bReadOnly` et les callbacks des chaînes,
  nombres, vecteurs et booléens. Les contrôles wxWidgets concernés respectent
  désormais `bReadOnly` et les chaînes déclenchent leur callback. Les champs
  texte valident maintenant aussi avec Entrée ; les flottants non finis ou
  invalides sont refusés. Les tests d'interface macOS couvrent notamment les
  transformations, mais la validation visuelle et le rafraîchissement pendant
  la saisie restent à vérifier, ainsi que les inspecteurs objet, scène et moteur
  sous Linux.
  Sources : [C++/CLI](../DirectZobEngine/Wrappers/ZobUserControls/ZobUserControls.cpp#L215),
  [wxWidgets](../DirectZobEditorWx/ZobControls.cpp#L280),
  [autres contrôles](../DirectZobEditorWx/ZobControls.cpp#L31).

- [ ] **Partiel — couleurs et groupes de propriétés.** C# propose une saisie
  numérique A/R/G/B et un sélecteur de couleur ; wxWidgets propose un sélecteur
  mais pas ces champs. Les groupes C# avec icône peuvent être repliés. Vérifier
  l'édition de l'alpha, les callbacks et l'ergonomie équivalente des groupes.
  Sources : [couleurs C++/CLI](../DirectZobEngine/Wrappers/ZobUserControls/ZobUserControls.cpp#L1256),
  [groupes C++/CLI](../DirectZobEngine/Wrappers/ZobUserControls/ZobUserControls.cpp#L1061),
  [wxWidgets](../DirectZobEditorWx/ZobControls.cpp#L370).

- [ ] **À vérifier — énumérations.** Les deux éditeurs proposent des choix
  simples, mais C# retrouve la sélection initiale à partir de `enumValues` ;
  wxWidgets utilise désormais `enumValues` pour la sélection initiale et
  respecte la lecture seule. Les métadonnées et la sérialisation des valeurs
  non contiguës sont testées sur macOS et Linux ; le rafraîchissement du
  contrôle et son parcours complet restent à valider dans l'interface.
  Sources : [C++/CLI](../DirectZobEngine/Wrappers/ZobUserControls/ZobUserControls.cpp#L789),
  [wxWidgets](../DirectZobEditorWx/ZobControls.cpp#L230).

### Vue 3D, caméras et simulation

- [ ] **Partiel — réglage du snap de translation et de rotation.** C# propose
  `None`, `0.1`, `0.5` et `1` et transmet le pas au moteur. Le calcul existe
  dans wxWidgets, mais son bouton est relié au gestionnaire virtuel vide de la
  classe de base. Permettre le choix et vérifier l'effet sur les deux types de
  manipulation.
  Sources : [C#](../DirectZobEditor/DirectZobEditorForm.cs#L834),
  [gestionnaire de base wxWidgets](../DirectZobEditorWx/MainWindow.h#L103),
  [calcul wxWidgets](../DirectZobEditorWx/ZobEditorManager.cpp#L202).

- [ ] **Partiel — commandes de rendu et état de l'éditeur.** C# propose des
  commandes directes pour wireframe, normales, grille et gizmos, et sauvegarde
  notamment ces options, les boîtes, le texte et le workspace dans
  `settings.json`. wxWidgets propose des commandes de grille et gizmos et
  expose des options moteur dans son inspecteur, mais aucun chargement ou
  enregistrement équivalent des préférences n'a été identifié. Reprendre la
  persistance et vérifier l'accès à chaque option, sans confondre raccourci de
  barre d'outils et absence de la capacité.
  Sources : [C#](../DirectZobEditor/DirectZobEditorForm.cs#L668),
  [préférences C++/CLI](../DirectZobEngine/Wrappers/DirectZobWrapper.cpp#L383),
  [wxWidgets](../DirectZobEditorWx/MainWindowInterface.cpp#L670),
  [options moteur](../DirectZobEngine/Rendering/Engine.cpp#L201).

- [ ] **Partiel — création des types de caméras et de lumières.** C# présente
  des choix de caméra fixe/FPS/orbitale et de lumière spot/point/directionnelle.
  Les actions wxWidgets créent respectivement une caméra de base et une lumière
  directionnelle ; leurs types sont également exposés dans l'inspecteur. Vérifier
  le changement de type et l'équivalence des parcours de création. Les deux
  entrées orbitales C# appellent toutes deux `CreateCamera("Orbital")` : ne pas
  présumer qu'elles produisent deux comportements distincts.
  Sources : [C#](../DirectZobEditor/DirectZobEditorForm.cs#L545),
  [caméras C#](../DirectZobEditor/DirectZobEditorForm.cs#L738),
  [wxWidgets](../DirectZobEditorWx/ZobEditorManager.cpp#L857),
  [types exposés](../DirectZobEngine/ZobObjects/Camera.cpp#L102).

- [ ] **À vérifier — sélection de caméra et navigation 3D.** Les deux éditeurs
  possèdent un sélecteur, la sélection d'objet dans la vue, le zoom et la
  navigation. Les raccourcis souris diffèrent ; wxWidgets ne rafraîchit pas la
  liste dans `OnCameraSelected` et sa sélection initiale vise `EditorCamera`.
  Comparer ajout/suppression de caméra, caméra active, navigation et
  sélection/désélection après chargement.
  Sources : [C#](../DirectZobEditor/DirectZobEditorForm.cs#L193),
  [navigation C++/CLI](../DirectZobEngine/Wrappers/EngineWrapper.cpp#L454),
  [wxWidgets](../DirectZobEditorWx/MainWindowInterface.cpp#L266),
  [navigation wxWidgets](../DirectZobEditorWx/ZobEditorManager.cpp#L516).

- [x] **Play, Pause, Stop et restauration.** wxWidgets utilise un instantané
  mémoire de la scène, et restaure notamment les transformations, propriétés et
  objets créés ou supprimés pendant la simulation. Le parcours des boutons est
  automatisé sur macOS et Linux avec affichage virtuel ; il a également été
  vérifié visuellement sur macOS.
  Sources : [C#](../DirectZobEditor/DirectZobEditorForm.cs#L586),
  [wxWidgets](../DirectZobEditorWx/MainWindowInterface.cpp#L220),
  [état wxWidgets](../DirectZobEditorWx/ZobEditorManager.cpp#L47).

### Outils, publication et diagnostic

- [ ] **Absent — fenêtre des matériaux.** C# énumère les matériaux chargés et
  affiche leur nom, les dimensions et une vignette de texture diffuse. Aucune
  fenêtre équivalente n'a été identifiée dans wxWidgets. Il s'agit d'une vue
  de consultation : l'ancien `SetName` est vide, pas d'édition de matériau
  démontrée.
  Sources : [fenêtre C#](../DirectZobEditor/MaterialsForm/ZobMaterialsForm.cs#L16),
  [vignette C#](../DirectZobEditor/MaterialsForm/Material.cs#L16),
  [menus wxWidgets](../DirectZobEditorWx/MainWindow.cpp#L216).

- [ ] **Absent — fenêtre d'inventaire des entités.** C# liste les entités non
  éditeur avec nom, type, identifiant et icône ; l'arbre wxWidgets affiche les
  objets, pas cet inventaire complet des composants et autres entités. Prévoir
  un affichage comparable et vérifier son actualisation.
  Sources : [C#](../DirectZobEditor/ZobEntityViewerForm.cs#L18),
  [informations C++/CLI](../DirectZobEngine/Wrappers/ZobObjectManagerWrapper.cpp#L555),
  [arbre wxWidgets](../DirectZobEditorWx/MainWindowInterface.cpp#L411).

- [ ] **Absent — régénérer les ZobIds.** Le menu C# appelle
  `RegenerateZobIds` ; aucune commande correspondante n'a été identifiée dans
  wxWidgets. Vérifier les références entre entités, l'unicité et la
  sauvegarde/relecture après régénération.
  Sources : [C#](../DirectZobEditor/DirectZobEditorForm.cs#L783),
  [wrapper](../DirectZobEngine/Wrappers/DirectZobWrapper.cpp#L317).

- [ ] **Absent — créer un pack de scènes `.dzp`.** L'outil C# permet d'ajouter
  plusieurs scènes, collecte les ressources déclarées dans leurs XML, copie
  notamment images, meshes, polices, MTL et textures `map_Kd`, réécrit les
  chemins absolus, écrit un fichier `0` contenant la scène d'entrée et produit
  une archive ZIP `0.dzp` avec un journal. Aucun parcours de publication
  équivalent n'a été identifié dans wxWidgets. Préserver le format lisible par
  le moteur, tester les références et erreurs, et remplacer le répertoire de
  sortie `D:\\` codé en dur par un choix portable. Les cases de la liste C# ne
  sont pas utilisées par le code de création du pack ; leur sémantique est à
  définir plutôt qu'à supposer.
  Sources : [interface C#](../DirectZobEditor/ZobPackerForm.cs#L26),
  [packer C#](../DirectZobEditor/Packer/ZobPacker.cs#L40).

- [ ] **Partiel — journal et signalement des erreurs.** C# affiche les
  événements colorés et ouvre une boîte de dialogue pour les erreurs. wxWidgets
  a un journal coloré, mais `UpdateLog` envoie les événements à `AddLog`, qui
  retourne immédiatement, puis les efface ; `FlushLog` consomme également les
  mêmes événements. Vérifier le traitement concurrent, l'affichage effectif et
  une notification explicite pour les erreurs importantes.
  Sources : [C#](../DirectZobEditor/DirectZobEditorForm.cs#L207),
  [wxWidgets](../DirectZobEditorWx/MainWindowInterface.cpp#L431),
  [consommation wxWidgets](../DirectZobEditorWx/ZobEditorManager.cpp#L592).

- [ ] **Partiel — informations d'état.** La barre C# indique notamment l'état
  de simulation, le workspace et la taille/ratio de la vue ; wxWidgets crée une
  barre d'état mais ces mises à jour n'ont pas été identifiées. Définir les
  informations à conserver et les vérifier lors des changements de scène, de
  taille et d'état.
  Sources : [C#](../DirectZobEditor/DirectZobEditorForm.cs#L154),
  [taille C#](../DirectZobEditor/DirectZobEditorForm.cs#L816),
  [wxWidgets](../DirectZobEditorWx/MainWindow.cpp#L259).

## Fonctions présentes à valider avant suppression du C#

Ces parcours ne sont pas classés « absents » : une implémentation existe des
deux côtés, mais la lecture ne prouve pas l'équivalence ou la fiabilité.

- [ ] Nouvelle scène, caméra d'édition, ouverture de mesh OBJ et affichage de
  la scène ; vérifier les ressources et l'arbre. Le support FBX est désactivé
  dans la configuration CMake actuelle ; ne pas le considérer comme validé.
- [ ] Inspecter et modifier nom, transformations locales/mondiales, propriétés
  physiques, composants, couleurs, paramètres moteur et éclairage ; sauvegarder
  puis rouvrir. Voir aussi les écarts de l'inspecteur ci-dessus.
- [ ] Sélectionner un objet dans l'arbre et la vue, le déplacer et le tourner
  selon les axes, en espace local et monde ; tester les gizmos, la grille et le
  zoom sur l'objet.
- [ ] Créer, dupliquer, masquer et reparenter des objets ; vérifier le
  traitement de leurs descendants et composants.
- [ ] Charger et exporter un asset, importer un mesh, puis vérifier les chemins
  et ressources après déplacement du workspace.
- [x] Exécuter une scène, mettre en pause, reprendre et arrêter ; comparer l'état
  sauvegardé avant et après simulation.

## Éléments déjà incomplets dans l'ancien éditeur

Ces points doivent être décidés ou spécifiés, pas présentés comme des
fonctionnalités C# éprouvées :

- Le menu `Load Texture` appelle un gestionnaire vide
  ([C#](../DirectZobEditor/DirectZobEditorForm.cs#L423)).
- Le bouton de mise à l'échelle sélectionne un mode, mais la branche `scale`
  des gizmos est vide ; le code wxWidgets ne l'implémente pas non plus
  ([C#](../DirectZobEditor/DirectZobEditorForm.cs#L709),
  [C++/CLI](../DirectZobEngine/Wrappers/Editor/ZobObjectsEditor.cpp#L179),
  [wxWidgets](../DirectZobEditorWx/ZobEditorManager.cpp#L354)).
- L'ancien sélecteur de référence d'entité construit une liste et des boutons,
  mais aucun gestionnaire de validation n'est visible
  ([C++/CLI](../DirectZobEngine/Wrappers/ZobUserControls/ZobUserControls.cpp#L911)).
- Le contrôle C# d'énumération multiple affiche une liste mais ses gestionnaires
  sont vides ; wxWidgets ignore ce type. Le contrôle d'action C# existe mais
  les exemples HUD de `WrapAction` sont commentés. Déterminer les cas réellement
  utilisés avant de spécifier ces contrôles
  ([C++/CLI](../DirectZobEngine/Wrappers/ZobUserControls/ZobUserControls.cpp#L684),
  [wxWidgets](../DirectZobEditorWx/Inspector.cpp#L196),
  [HUD](../DirectZobEngine/Components/HudComponents/ZobComponentText.cpp#L42)).
- Une fenêtre de chargement et un callback de progression existent en C#, mais
  l'appel à `LoadScene` passe `null` comme callback de progression. Ne pas
  considérer la barre de progression comme opérationnelle sans test
  ([C#](../DirectZobEditor/DirectZobEditorForm.cs#L328)).

## Validation de la migration

Pour chaque case : préciser les comportements attendus, ajouter les tests
unitaires ou d'intégration adaptés, et exécuter les scénarios d'interface sur
macOS et Linux. Vérifier les fichiers `.dzs`, `.dza` et `.dzp` avec
des ressources représentatives, les messages d'erreur, ainsi que les limites
FBX. La suppression du C# et de ses wrappers ne doit intervenir qu'une fois
l'inventaire complété, les écarts traités et les workflows validés.
