# DirectZob

- Utiliser CMake et les scripts existants pour compiler et tester les changements concernés.
- Valider macOS localement lorsque c'est pertinent. Pour le moment, ne pas considérer les échecs des pipelines macOS Azure comme bloquants.
- Vérifier les pipelines Linux et Windows Azure lorsque la validation du commit poussé est demandée ; distinguer compilation, tests automatisés et vérification visuelle.
- Pour les changements affectant le moteur ou le rendu, proposer une vérification visuelle de la scène voiture lorsque pertinente. Ne pas la déclarer réussie sans confirmation.
- Mettre à jour les documents de suivi concernés lorsque leur état ou leurs critères changent. Signaler les validations non réalisées et les limitations restantes.
- Ne pas créer de commit ni pousser sans demande ou autorisation explicite.
