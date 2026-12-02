# Tests de non-régression à réaliser

## Objectif et état actuel

Cette liste propose des tests Google Test pour accompagner la migration CMake
et le transfert des fonctionnalités de l'éditeur C# vers wxWidgets. Elle est
établie par lecture du code le 1er décembre 2026 ; les cases cochées désignent
des scénarios implémentés et validés, les autres des travaux à compléter.
Elle ne garantit pas à elle seule l'absence de régression.
L'[inventaire des éditeurs](migration-editeur-csharp-wxwidgets.md)
précise les comportements à reprendre et les questions encore ouvertes.

La suite est assemblée dans
[`test.cpp`](../DirectZobEngine_unittests/test.cpp) et ses fichiers
[`tests/`](../DirectZobEngine_unittests/tests/). Elle vérifie notamment le
constructeur de vecteur, les matrices, les transformations d'une hiérarchie,
la réinitialisation de colliders primitifs, deux meshes OBJ et le chargement,
déchargement et rechargement d'une scène. Les anciens tests `ZOBGUID` sont
commentés. Sur le Mac arm64 testé et dans le build Azure Linux, 54 tests
passent et le test FBX est ignoré. Le moteur compile aussi dans le build Azure
Windows, qui n'exécute pas les tests.

La configuration [CMake](../CMakeLists.txt) désactive actuellement FBX et
enregistre un exécutable de tests dans CTest. Les commandes de build et de test
figurent dans le [README](../README.md).

## Priorités et méthode

- **P0** : protéger les parcours critiques et les régressions déjà rencontrées,
  avant la suite des changements importants sur le moteur et l'éditeur.
- **P1** : compléter les contrats du moteur et les workflows de migration.
- **P2** : approfondir les cas limites et les fonctionnalités conditionnelles.

Pour chaque case : choisir une fixture minimale et versionnée, définir le
résultat attendu, implémenter les assertions, puis exécuter le test sur macOS
et Linux. Ne cocher qu'après validation ; noter les
échecs, les dépendances et les tests ignorés avec leur raison. Certains
scénarios décrivent un **comportement cible** encore absent ou à spécifier :
ne pas figer un bug actuel comme référence et ne pas supposer qu'un test cible
passera avant sa correction.

Les tests doivent être indépendants, nettoyer leur état moteur et leurs
fichiers temporaires, et éviter d'écrire dans les ressources versionnées.
Comparer les nombres flottants avec une tolérance justifiée. Préférer des
fixtures petites et déterministes ; vérifier la disponibilité et les droits
des ressources existantes avant de les réutiliser. La suite actuelle initialise
un moteur partagé : l'exécution aléatoire a été vérifiée sur macOS, mais
l'exécution parallèle n'est pas validée.

## P0 — Scènes, physique et ressources

### Avancement

Les 39 tests [`RegressionP0`](../DirectZobEngine_unittests/tests/RegressionP0.h)
vérifient notamment scènes et assets, hiérarchie, duplication, colliders,
caméras, chemins, OBJ/MTL/textures, packs et erreurs de chargement. Les
[fixtures](../DirectZobEngine_unittests/fixtures/p0/) sont copiées dans des
répertoires temporaires pour les tests qui écrivent. Les archives de test
contiennent une entrée `0` sans saut de ligne ; celle avec ressources utilise
une copie de [`camera.png`](../resources/camera.png) comme texture.

Les scénarios P0 ci-dessous sont validés sur macOS et Linux. Les tests ne
remplacent pas les vérifications visuelles complémentaires de l'éditeur.
Le workflow Play/Pause/Stop wxWidgets utilise un instantané mémoire ; ses
opérations de capture et restauration sont testées au niveau moteur, et
l'utilisateur a validé le workflow visuellement sur macOS. Le nouveau test
[`EditorP0.cpp`](../DirectZobEngine_unittests/EditorP0.cpp) déclenche les vrais
boutons et vérifie simulation, pause, reprise et restauration de scène ; il
passe sur macOS et sous Linux avec affichage virtuel (build Azure 2240).
Le thread de rendu est maintenant arrêté avant la destruction de l'éditeur ;
la création des bitmaps et la fin du chargement des scènes sont traitées sur
le thread de l'interface. L'utilisateur a confirmé le fonctionnement sur
macOS après cette modification ; le test automatisé passe aussi sous Linux.
Un test supplémentaire vérifie que la régénération des identifiants conserve
le type et le sous-type des objets, caméras et lumières.
Le test OBJ vérifie les sommets, normales, UV, matériau, pixel de texture et
déchargement ; le test de hiérarchie vérifie aussi la suppression des
identifiants du sous-arbre. Les tests de scènes vérifient également le chemin
et une propriété du mesh après relecture, les colliders et les ressources lors
des transitions et de la création d'une scène vide. Les tests de caméras
couvrent le remplacement automatique de la caméra supprimée, les sélections en
attente et le diagnostic sans caméra. Les tests ajoutés localement couvrent
également la récupération après une ressource de scène manquante et les
références d'objets internes et externes lors d'une duplication et après
sauvegarde/relecture, ainsi que la pause et la reprise de la physique pendant
des images moteur, avec un corps statique et un corps dynamique. Les tests
couvrent aussi les
références vers des composants : type incompatible, duplication interne et
externe, sauvegarde/relecture et restauration d'instantané. Les références
vers les objets et composants supprimés sont effacées automatiquement. La
suppression simultanée de sous-arbres voisins est également vérifiée.
La réutilisation d'un chemin invalide son ancien chemin résolu et ses données ;
un chemin relatif déjà résolu suit le déplacement du workspace. L'import d'un
asset avec et sans parent vérifie le remappage des références internes et la
conservation des références externes.
Sur macOS et dans le build Azure Linux 2237, 54 tests passent et le test FBX
reste ignoré. La scène voiture a été validée
visuellement après les dernières corrections moteur.

Les derniers ajouts, validés sur macOS et Linux, vérifient les références lors
du chargement et de la relecture d'une scène, les chemins et matériaux des
assets importés, les liens de hiérarchie après reparentage et les références
effectivement résolues après relecture d'une duplication. Le cycle de vie
charge désormais deux scènes distinctes avec des meshes et matériaux différents
avant de recharger la première. Un chemin absolu externe au workspace est
également testé en sérialisation/relecture.
La correction des transformations et de leur quaternion sérialisé est validée
par les tests macOS et Linux ; la scène voiture a été vérifiée visuellement.
Les références de la seconde scène et leur suppression au retour à la première
scène sont également vérifiées sur macOS et Linux.
Le test de physique vérifie également l'accumulation de deux demi-pas, le
déplacement d'un corps dynamique, l'immobilité d'un corps statique et leur
destruction sur macOS et Linux. La pause et la reprise sont testées séparément
pendant des images moteur.

### Scènes et objets

- [x] **Chargement représentatif** : charger une petite scène `.dzs` avec
  hiérarchie, caméra, lumière, mesh et composants ; vérifier leurs propriétés
  et leurs références, pas seulement les nombres d'objets et de matériaux.
- [x] **Sauvegarde puis relecture** : créer ou modifier une scène, la
  sauvegarder dans un répertoire temporaire, la décharger et la recharger ;
  comparer noms, hiérarchie, transformations, composants, propriétés, caméra
  active et chemins de ressources attendus.
- [x] **Cycles de vie** : charger A, décharger, charger B puis recharger A ;
  vérifier l'absence d'objets, matériaux, caméras ou références résiduels et
  que le résultat de A est stable. Couvrir aussi la création d'une scène vide.
- [x] **Erreur de chargement** : fichier absent, XML malformé et ressource
  manquante ; définir le contrat d'erreur, vérifier son signalement, l'absence
  de crash et la possibilité de charger ensuite une scène valide. Ces cas
  peuvent nécessiter une correction du moteur.
- [x] **Hiérarchie** : création, reparentage et suppression d'un sous-arbre ;
  vérifier parents, enfants, références et gestion des transformations selon
  le contrat retenu. Définir et tester le refus des cycles et de l'auto-parentage.
- [x] **Identifiants et duplication** : dupliquer un objet avec enfants et
  composants ; vérifier l'unicité des identifiants, les propriétés copiées et
  les références internes vers les copies et externes vers les objets
  d'origine. Vérifier la persistance des identifiants et références après
  sauvegarde/relecture.

### Physique et caméras

- [x] **Colliders primitifs** : conserver le test existant box/sphere/capsule ;
  compléter par création via chargement de scène, initialisation répétée,
  déchargement et rechargement. Vérifier un seul collider attendu par forme
  et l'absence de crash ou de corps résiduel.
- [x] **Simulation et arrêt** : avec un pas de temps contrôlé, vérifier qu'un
  corps dynamique évolue, qu'un corps statique reste immobile et qu'une pause
  n'avance pas la simulation ; tester la reprise et la destruction propre.
- [x] **Caméra de scène** : charger une scène avec caméra active, vérifier sa
  sélection après chargement et son remplacement/suppression ; tester aussi
  une scène sans caméra, avec un résultat et un diagnostic définis. En cas de
  suppression de la caméra active, la caméra en attente est choisie si elle
  existe, sinon une caméra restante est activée automatiquement.
- [x] **Play/Pause/Stop éditeur** : depuis un état connu, lancer, modifier par
  simulation, suspendre, reprendre puis arrêter ; vérifier la restauration de
  la scène d'avant Play, y compris les transformations, propriétés et objets
  créés ou supprimés pendant la simulation. La restauration par instantané est
  implémentée et le parcours automatisé sur macOS et Linux avec affichage
  virtuel.

### Fichiers et meshes

- [x] **Chemins** : sérialiser/désérialiser `ZobFilePath` et vérifier nom,
  fichier, caractère relatif ou absolu et chemin résolu. Couvrir espaces,
  séparateurs, dossier temporaire déplacé et ressource absente sur macOS et
  Linux ; respecter le contrat existant des chargeurs.
- [x] **OBJ et matériaux** : ajouter une fixture OBJ/MTL minimale avec
  positions, normales, UV et texture ; vérifier géométrie, affectation du
  matériau et résolution de la texture, puis le déchargement.
- [x] **Export/import d'asset** : sauvegarder un objet avec enfant, composant
  et ressource en `.dza`, puis le réimporter avec et sans parent ; comparer la
  hiérarchie, les propriétés, les références et les chemins.
- [x] **Pack existant** : charger un `.dzp` de test contenant scène d'entrée,
  mesh et texture ; vérifier scène et ressources, puis déchargement et
  chargement d'une scène hors archive. Signaler explicitement une archive
  absente ou invalide sans crash : contrat à définir si nécessaire.

## P1 — Contrats moteur et migration de l'éditeur

### Avancement : mathématiques, objets et composants

Sur macOS et Linux, les tests couvrent les calculs non dégénérés, le
reparentage avec conservation de la transformation monde, les variables
exposées et le partage d'un matériau. Ils vérifient aussi la création,
l'initialisation et la destruction des douze types de composants présents
dans les scènes, ainsi que le diagnostic d'un type inconnu. Un test
complémentaire vérifie une propriété propre à chacun de ces types après
initialisation ; il est validé sur macOS mais reste à exécuter sous Linux.
Les cas de vecteur nul et de matrice singulière restent à définir avant tout
test.

La scène voiture a été vérifiée visuellement sur macOS après les corrections
moteur. Le pipeline Linux du commit `dc5dc50` a exécuté 65 tests avec succès ;
le test FBX reste ignoré lorsque son SDK est absent.

### Mathématiques, objets et composants

- [x] **Vecteurs et matrices** : addition, produit scalaire/vectoriel,
  normalisation d'un vecteur non nul, composition et inversion de
  transformations ; comparer à des résultats connus avec tolérance. Définir
  les cas dégénérés avant de tester vecteur nul ou matrice singulière.
- [x] **Transformations** : compléter les tests de hiérarchie existants par
  position/rotation/échelle locales et monde, avec parent transformé et
  reparentage ; vérifier les valeurs selon la convention du moteur.
- [ ] **Fabrique et cycle des composants** : créer les types effectivement
  utilisés, vérifier leur association à l'objet, leur initialisation, leurs
  propriétés et leur destruction ; vérifier le diagnostic d'un type inconnu.
- [x] **Variables exposées** : modifier puis sérialiser/recharger booléens,
  entiers signés/non signés, réels, chaînes, vecteurs, couleurs, énumérations
  et références ; vérifier types, valeurs, lecture seule et callbacks lorsqu'ils
  s'appliquent, y compris une énumération non contiguë.
- [x] **Ressources partagées** : charger deux objets utilisant un même mesh
  ou matériau, supprimer l'un puis décharger la scène ; vérifier la validité
  de l'autre et l'absence d'état résiduel.

### Fonctionnalités à reprendre dans wxWidgets

Les assertions portent sur la logique métier accessible sans interface ; si
elle est actuellement liée à wxWidgets, prévoir une séparation adaptée lors
de l'implémentation plutôt que supposer qu'elle existe déjà.

- [ ] **Commandes d'objets** : création, duplication, suppression, visibilité,
  sélection/désélection et reparentage ; vérifier l'objet ciblé, les
  descendants et l'état après sauvegarde/relecture.
- [ ] **Inspecteur** : vérifier propagation des modifications et callbacks,
  valeurs initiales d'énumérations non contiguës, références d'entités et
  respect de la lecture seule. Définir le comportement d'une référence
  supprimée ou incompatible.
- [ ] **Sprite, caméra et lumière** : créer chaque type retenu, modifier ses
  propriétés, sauvegarder/recharger et vérifier la ressource et le type.
- [ ] **Gizmos et snap** : tester les calculs de translation et rotation en
  espaces local/monde avec snap désactivé puis activé ; définir les arrondis
  pour valeurs négatives et limites de pas.
- [ ] **État et préférences** : enregistrer puis recharger les options
  retenues de l'éditeur ; vérifier valeurs et gestion d'un fichier invalide.
- [ ] **Publication** : quand le packer wxWidgets existera, créer un pack à
  partir de plusieurs scènes et ressources, puis le charger avec le moteur ;
  vérifier scène d'entrée, chemins, dépendances et signalement d'une
  ressource absente. Définir le traitement des collisions de noms.
- [ ] **Régénération des identifiants** : après spécification et portage,
  vérifier unicité, mise à jour des références et sauvegarde/relecture.
- [ ] **Journal** : vérifier que les événements et erreurs sont transmis une
  fois au destinataire attendu, sans perte entre producteurs et consommateurs.

## P2 — Formats et rendu

- [ ] **glTF texte** : créer une fixture `.gltf` minimale compatible avec le
  chargeur actuel et vérifier géométrie, sous-meshes, matériau et
  transformations. Définir ensuite les cas à prendre en charge : indices de
  tailles différentes, attributs optionnels, transformations TRS, données
  entrelacées et fichiers invalides. Ces capacités ne sont pas acquises.
- [ ] **GLB** : si le support binaire est retenu, ajouter une fixture `.glb`
  et vérifier son chargement et les erreurs ; la détection actuelle de
  l'extension ne démontre pas son support.
- [ ] **FBX** : lorsque le support sera rétabli, réactiver le test existant et
  ajouter une fixture représentative avec matériau et transformations. Garder
  un motif d'ignorance explicite là où le SDK est indisponible.
- [ ] **Textures et rendu CPU** : tester décodage et dimensions de petites
  images représentatives, profondeur, clipping et pixels de triangles
  déterministes dans un framebuffer hors écran si possible. Pour une image de
  référence, définir les tolérances et vérifier leur stabilité multiplateforme
  avant d'en faire un critère bloquant.

## Vérifications complémentaires hors Google Test

Les tests unitaires ou d'intégration ne prouvent pas à eux seuls que les
fenêtres fonctionnent ni que les builds sont portables :

- [ ] Construire moteur, exécutable, éditeur et tests avec CMake sur macOS
  arm64 et Linux x64 ; tester aussi le moteur sans wxWidgets.
- [ ] Lancer les tests via CTest sur chaque plateforme, enregistrer les
  résultats et les cas ignorés ; vérifier que les échecs produisent un code de
  sortie non nul et rendent la CI rouge.
- [ ] Lancer l'exécutable avec une scène et l'éditeur, vérifier affichage,
  caméra, interaction et fermeture. Le smoke test actuel ne compare pas le
  rendu et son XML ne prouve pas à lui seul la correction de la scène.
- [ ] Valider dans l'interface les workflows de
  [l'inventaire éditeur](migration-editeur-csharp-wxwidgets.md), notamment
  dialogues, arbre, inspecteur, navigation, simulation, notifications et
  publication, sur macOS et Linux.

Ces vérifications complètent les Google Tests ; elles ne doivent pas être
marquées comme réussies sur une plateforme sans exécution effective.
