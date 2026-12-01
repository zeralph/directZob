# Modernisation : état des lieux et plan

Objectif : remplacer Gyp par CMake, puis reprendre toutes les fonctionnalités
de l'éditeur C# dans wxWidgets avant de supprimer l'ancien éditeur. La
validation du moteur et de l'éditeur se concentre sur macOS et Linux ; Windows
n'est pas validé dans ce travail. Préserver la configuration Windows existante
sans la présenter comme vérifiée. Les plateformes ciblées restent à vérifier
sur des environnements propres.

## Build actuel

[`DirectZob.gyp`](../DirectZob.gyp) déclare une bibliothèque statique
`DirectZobEngine`, l'exécutable `DirectZobExe` et un `DirectZobEditor` qui
correspond à **l'éditeur wxWidgets**, pas au projet C#. Il inclut les cibles
MiniFB, TinyXML, nanojpeg, lodepng et TGA. Le C# est défini séparément par
[`DirectZobEditor.sln`](../DirectZobEditor.sln) et son
[`csproj`](../DirectZobEditor/DirectZobEditor.csproj).

[`defaults.gypi`](../defaults.gypi) configure notamment C++17 sur Windows et
macOS, macOS arm64 et une cible macOS 15.0. Linux n'y déclare pas explicitement
de standard C++. Les configurations et scripts constituent une photographie
historique, non une matrice de support vérifiée.

Les bibliothèques FBX SDK, ReactPhysics3D, Gainput, Optick, PhysFS et tinygltf
sont liées par des chemins spécifiques aux plateformes, avec des binaires dans
[`dependencies/`](../dependencies/). Les architectures, versions, licences,
provenance, compatibilité ABI et possibilités de reconstruction restent à
auditer avant de modifier la distribution de ces dépendances.

### Écarts et risques observés

- [`buildWindows.bat`](../buildWindows.bat) suppose des fichiers de génération
  sous `DirectZobEngine/` qui ne sont pas présents dans le dépôt actuel ; le Gyp
  principal est à la racine. Le pipeline Windows utilise désormais CMake.
- [`buildLinux.sh`](../buildLinux.sh) génère dans `build/`, mais copie ensuite
  depuis un ancien chemin sous `DirectZobEngine/build/`. Les scripts et la CI
  doivent être vérifiés avant d'être utilisés comme procédure fiable.
- Gyp et les options communes contiennent des chemins `wx-config` absolus ou
  relatifs à des installations locales ; même des cibles non éditeur peuvent
  hériter de ces options. Les scripts comprennent aussi des installations de
  paquets et des opérations de nettoyage ou de copie : les lire avant exécution.
- Sur un système de fichiers sensible à la casse, certains chemins Gyp ne
  correspondent pas à la casse des fichiers suivis : `Text2D.h` contre
  `text2D.h`, et `DefaultFont*.h` contre `defaultFont*.h`.
- La solution C# référence `DirectZobDInterop.vcxproj` dans un ancien répertoire
  de build. Aucune cible `DirectZobDInterop` n'est déclarée dans le Gyp racine :
  sa génération et la compilation de cet éditeur demandent une investigation.
- Les pipelines CMake séparent les builds moteur et éditeur wxWidgets ; ceux du
  moteur sur macOS et Linux exécutent aussi les tests. Leur présence ne démontre
  pas qu'ils réussissent sur les agents Azure, ni que les applications
  s'affichent correctement.

### Vérification locale macOS

Le 28 novembre 2026, sur ce Mac arm64 avec Apple Clang 21 et wxWidgets 3.2.6
déjà présent, une génération Gyp Make puis une compilation Release ont produit
`DirectZobExe` et l'éditeur wxWidgets en arm64. La vérification a porté sur
l'arbre de travail existant, qui comportait déjà des modifications locales.
L'option `--help` de l'exécutable a été lancée ; ni scène ni interface éditeur
n'ont été testées.

La compilation a été effectuée dans un répertoire isolé : le script Gyp généré
`gyp-mac-tool` a dû utiliser `python3`, `wx-config` a été ajouté au `PATH` et un
lien local vers `dependencies/` a compensé les chemins de bibliothèques
relatifs au répertoire de génération. Le script de build du dépôt n'a pas été
exécuté.

L'éditeur de liens a ignoré la bibliothèque FBX SDK macOS fournie, qui contient
`i386` et `x86_64` mais pas `arm64`. Les binaires ont néanmoins été produits ;
cela ne valide pas les fonctionnalités FBX. L'éditeur dépend aussi de
bibliothèques wxWidgets dynamiques liées à leur chemin local. Ce résultat ne
prouve donc ni la portabilité du build ni la compatibilité des ressources.

Le 1er décembre 2026, `buildMacos.sh Release` a produit l'exécutable arm64 et
la scène `_carTest.dzs` a terminé un smoke test après correction d'une double
initialisation des colliders primitifs. Des meshes FBX de cette scène ne sont
pas chargés : le résultat ne valide donc pas son rendu complet. Le script
`carTestMacos.sh` lance la scène sans arrêt automatique.
Après correction du rafraîchissement de la fenêtre Cocoa, l'utilisateur a
confirmé que la scène s'affichait. Le message initial « NO CAMERA » précède le
chargement ; la scène sélectionne ensuite `rearCamera`.

## Vérification existante

Le projet [`DirectZobEngine_unittests`](../DirectZobEngine_unittests/) utilise
Google Test et teste notamment vecteurs, matrices, objets, meshes et chargement
de scènes. Un projet Visual Studio existe ; sur macOS,
[`testMacos.sh`](../testMacos.sh) compile et lance la suite en Release. Le
[`main`](../DirectZobEngine_unittests/test.cpp) transmet le code de résultat
de Google Test.

Sur ce Mac arm64, 14 tests passent et le test FBX est ignoré car le support FBX
est désactivé. Le test de scène vérifie 34 matériaux dans cette configuration,
contre 38 lorsque le support FBX est disponible. Les instructions et les
dépendances sont décrites dans le [README](../README.md).

Les scripts `smokeTest*` lancent l'exécutable avec `--test` et une scène ; le
code interrompt la boucle après 200 frames et écrit un fichier XML de résultat.
Ce chemin ouvre une fenêtre et ne constitue pas un test de rendu automatisé
comparant des images. Le résultat XML est construit avec zéro échec en fin de
boucle : il ne suffit pas à lui seul à établir que la scène est correcte.

### Première configuration CMake

[`CMakeLists.txt`](../CMakeLists.txt) construit le moteur, l'exécutable et
l'éditeur wxWidgets, ainsi que les tests en option. L'éditeur peut être
désactivé pour construire le moteur sans wxWidgets. La configuration utilise
les bibliothèques natives du dépôt et n'active pas FBX ; Gyp reste disponible.

Sur ce Mac arm64, la configuration Release a compilé les trois cibles et
CTest a exécuté 14 tests avec un test FBX ignoré. Une compilation sans
wxWidgets ni Google Test a également réussi. L'utilisateur a confirmé
l'affichage de la scène voiture et de l'éditeur avec les binaires CMake ;
la compilation, le lancement d'une application et les tests ont depuis été
confirmés sous Linux. L'éditeur Linux reste à valider ; Windows est hors du
périmètre de validation actuel. Les commandes figurent dans le
[README](../README.md).

## Plan de développement

La migration CMake commence avec les tests existants comme première référence.
Elle progresse en parallèle avec le renforcement des tests, sans prétendre que
la couverture actuelle est suffisante. Le portage des fonctionnalités suit la
validation du moteur et de l'éditeur wxWidgets sur macOS et Linux ; la
suppression du C# intervient en dernier.

### 1. Migrer le build vers CMake et valider macOS et Linux

- Valider macOS arm64 et Linux x64. Définir les versions de systèmes et de
  compilateurs retenues, les prérequis et les procédures reproductibles.
- Reproduire les cibles moteur, exécutable et éditeur wxWidgets, ainsi que
  leurs sources, options et dépendances. Garder possible la compilation du
  moteur sans imposer wxWidgets.
- Traiter les dépendances natives et leurs architectures, notamment le FBX
  SDK, les frameworks macOS, les bibliothèques Linux et les DLL Windows. Ne pas
  considérer un lien réussi comme une validation des fonctionnalités absentes.
- Intégrer les Google Tests au build CMake, comparer les résultats et le rendu
  à la référence, puis actualiser scripts, CI et documentation.

**Critère de passage :** sur macOS et Linux, le moteur,
l'exécutable et l'éditeur wxWidgets compilent et se lancent ; les tests et
vérifications applicables sont exécutés et leurs résultats documentés. Les
éventuelles limites de compatibilité sont identifiées, sans les confondre avec
une validation complète.

### 2. Renforcer les tests de non-régression

- Suivre la [liste priorisée de tests à réaliser](tests-non-regression.md),
  ainsi que les validations complémentaires qui ne relèvent pas des seuls
  Google Tests.
  - Sur macOS arm64, 27 tests P0 et un test de régénération d'identifiants ont
    été ajoutés : 42 tests passent au total, avec le test FBX ignoré. Leur
    couverture reste partielle. L'utilisateur rapporte que la suite passe
    également sous Linux. Windows n'est pas validé.
- Inventorier les comportements et formats à préserver, ainsi que les tests et
  ressources déjà disponibles. Compléter les tests Google Test pour couvrir
  les fonctions critiques du moteur, notamment transformations, physique,
  chargement et sauvegarde de scènes et de ressources, et création de packs.
- Établir des scènes représentatives et des références pour le rendu CPU ;
  compléter les tests unitaires par des vérifications de rendu et de lancement
  fiables lorsque les tests unitaires ne suffisent pas.
- Rendre les tests reproductibles et exploitables par les scripts et la CI,
  avec un code de sortie reflétant les échecs. Recenser explicitement les
  tests ignorés et leurs raisons, notamment le support FBX sur macOS arm64.

**Critère de passage :** une référence documentée et des tests suffisants pour
détecter les régressions importantes sont disponibles avant de remplacer Gyp ;
leurs limites et les comportements encore non vérifiés sont connus.

### 3. Migrer les fonctionnalités C# vers wxWidgets

- Suivre les écarts et validations dans
  [l'inventaire de migration des éditeurs](migration-editeur-csharp-wxwidgets.md).
- Inventorier **toutes** les fonctionnalités et tous les workflows de
  [`DirectZobEditor/`](../DirectZobEditor/), puis les comparer à ceux de
  [`DirectZobEditorWx/`](../DirectZobEditorWx/). Suivre leur reprise et leur
  validation fonctionnalité par fonctionnalité.
- Reprendre notamment l'édition et la sauvegarde de scènes, la hiérarchie,
  l'inspecteur, les matériaux, les caméras, les gizmos, l'exécution et la
  physique, ainsi que la création de packs. Cette liste est un point de départ,
  pas une limitation du périmètre.
- Préserver les formats et les workflows existants ; ajouter les tests de
  non-régression nécessaires et vérifier les fonctionnalités reprises sur
  macOS et Linux.

**Critère de passage :** l'inventaire est complet et chaque fonctionnalité de
l'éditeur C# a été reprise et validée dans wxWidgets sur les plateformes
concernées, avec les incompatibilités éventuelles traitées.

### 4. Supprimer l'éditeur C#

- Une fois la reprise validée, supprimer le projet C#, ses dépendances et les
  éléments d'interopérabilité devenus inutiles, après avoir identifié leurs
  éventuels autres usages.
- Mettre à jour la solution, les scripts, la CI et la documentation ; relancer
  les builds et les tests sur macOS et Linux.

**Critère de passage :** aucune fonctionnalité ou dépendance encore nécessaire
ne repose sur l'éditeur C#, et les validations multiplateformes restent
concluantes après sa suppression.

Tout au long du plan, préserver le rendu CPU et la compatibilité existante. Les
systèmes de chargement de fichiers, déjà multiplateformes et développés pour le
projet, doivent rester inchangés ; leur comportement devra être vérifié.

## Questions ouvertes

- Quelles versions de compilateurs et de systèmes d'exploitation cibler ?
- Comment rétablir et vérifier les fonctionnalités FBX sur macOS arm64 ?
- Quels scénarios et ressources constituent une référence représentative pour
  les tests de rendu et la compatibilité des formats ?
- Quelle frontière retenir entre l'éditeur wxWidgets et le moteur ?
