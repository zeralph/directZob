---
name: azure-build-status
description: Vérifie les builds Azure Pipelines DirectZob pour un commit ou une branche, examine les échecs et résume les validations Linux et Windows. À utiliser pour les demandes de statut CI ou de diagnostic des pipelines Azure.
---

# Suivi Azure Pipelines DirectZob

Utiliser l'API REST Azure DevOps en lecture seule : `https://dev.azure.com/zeralph/DirectZob/_apis/build`. La page des builds est https://dev.azure.com/zeralph/DirectZob/_build. L'accès public fonctionne actuellement sans authentification ; en cas d'échec réseau ou d'accès refusé, le signaler plutôt que supposer un résultat.

1. Identifier le commit et la branche demandés. À défaut, utiliser `git rev-parse HEAD` et la branche courante ; préciser que les modifications locales non commitées ne sont pas couvertes par Azure.
2. Consulter les définitions (`/definitions?api-version=7.1`) et les builds (`/builds?api-version=7.1&queryOrder=queueTimeDescending`). Filtrer les builds par `sourceVersion` exact et branche, et parcourir les pages si nécessaire en utilisant le jeton de continuation. Pour une branche ou un build explicitement demandé, adapter le filtre et indiquer précisément le commit examiné. Ne pas substituer silencieusement un ancien commit lorsqu'aucun build ne correspond.
3. Examiner séparément moteur et éditeur pour Linux et Windows, selon les définitions disponibles et les plateformes demandées. Vérifier la configuration courante des pipelines plutôt que supposer ce qu'ils testent : `azure_build_linux.yml` exécute les tests moteur, `azure_build_linux_editor.yml` les tests éditeur, `azure_build_windows.yml` compile le moteur et `azure-pipelines.yml` compile l'éditeur Windows. Ces fichiers peuvent évoluer.
4. Pour chaque build correspondant, relever son identifiant, son lien, `status` et `result`. Si plusieurs exécutions correspondent à une définition, utiliser la plus récente et signaler les tentatives antérieures pertinentes. Distinguer en attente, en cours, réussite avec avertissements, échec et annulation. Signaler séparément toute définition attendue sans build correspondant.
5. Pour les échecs ou avertissements significatifs, consulter `/builds/{id}/timeline?api-version=7.1`, puis les logs des tâches concernées via les liens de la timeline ou `/builds/{id}/logs/{logId}?api-version=7.1`. Résumer la première erreur utile, son étape et son lien ; distinguer échec d'infrastructure et erreur du projet lorsque les éléments le permettent. Ne pas exposer d'éventuels secrets présents dans les logs.
6. Présenter un bilan par plateforme et cible, en distinguant compilation, tests automatisés et validation visuelle. Ne pas déduire qu'un test a été exécuté d'un simple build réussi. Pour macOS, privilégier la validation locale et ignorer les résultats Azure macOS sauf demande explicite ; ne rapporter une validation locale ou visuelle que si elle a effectivement été constatée.

Cette skill effectue uniquement des consultations ; ne lancer de build distant, modifier le dépôt, créer de commit ou pousser que sur demande ou autorisation explicite.
