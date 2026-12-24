# Changements

## Version 1.47.0
1. La fenêtre s'affiche tout de suite avec le dernier nombre connu, marqué "mise à jour en cours". Le reste se prépare pendant ce temps.
2. OBS reçoit un message seulement quand un nombre change, au lieu de demander trois fois par seconde.
3. Un nouveau nombre arrive en moins d'une seconde. Le contrôle de la page passe à toutes les 3 secondes, avec moins de travail pour le navigateur.
4. Une page Studio qui reçoit encore des données n'est plus rechargée pour vérification.
5. Brave, Chrome, Edge, Opera, Vivaldi et Firefox sont trouvés par le registre Windows. Firefox est affiché comme non compatible.
6. Navigateur fermé pendant que le logiciel tourne : il se rouvre tout seul, avec un délai qui augmente.
7. Internet coupé et session Google expirée sont affichés clairement. Les pages reprennent après une coupure ou une sortie de veille.
8. Tous les processus du logiciel s'arrêtent quand tu quittes, relais compris.
9. L'aperçu fermé reprend une petite taille et rend sa mémoire. L'animation du nombre demande moins de calcul et s'arrête quand la fenêtre est réduite.

## Version 1.46.0
1. Le fichier à télécharger porte maintenant le nom et la version : `SublyCount-1.46.0.exe`. La version est aussi écrite en haut de l'installateur.
2. Démarrage encore un peu plus court : le navigateur travaille avant même que la fenêtre s'affiche, et le premier nombre est confirmé deux fois plus vite.
3. Le journal note le temps du premier nombre à chaque lancement.

## Version 1.45.0
1. Fermer puis rouvrir SublyCount : les pages reviennent tout de suite. L'extension les bloquait pendant 20 secondes.
2. Navigateur ouvert : l'extension est prévenue dès que le logiciel démarre et la fenêtre s'intègre avant le chargement de YouTube Studio.
3. Le nombre est lu dès qu'il s'affiche, sans attendre la fin du chargement de la page.
4. Sans réseau au démarrage du PC, les pages se rechargent toutes seules.
5. Relancer SublyCount pendant sa fermeture marche maintenant du premier coup.

## Version 1.44.0
1. Démarrage plus rapide. Navigateur fermé : il s'ouvre tout de suite avec ta page, sans les 11 secondes d'attente.
2. Les pages YouTube Studio entrent dans le logiciel pendant leur chargement, les deux en même temps.

## Version 1.43.3
1. La fenêtre de l'extension dit maintenant que le nom du dernier abonné public est transmis au logiciel, sur ce PC.
2. Images de la page du projet refaites avec la version actuelle.

## Version 1.43.2
1. Mise à jour automatique activée avec les nouveautés 1.43. Installe la à la main une fois.

## Version 1.43.1
1. Correction : après une mise à jour faite navigateur fermé, le compteur pouvait rester en attente. Le logiciel relance l'extension tout seul.

## Version 1.43.0
1. Le dernier abonné public s'affiche à la place de la dernière actualisation. L'heure de lecture passe sous le nombre.
2. Extension 2.16 : elle lit aussi la carte "Abonnés récents" de YouTube Studio.

## Version 1.42.1
1. Mise à jour automatique activée : cette version est signée. Installe la à la main une fois, les suivantes seront proposées dans le logiciel.

## Version 1.42.0
1. Dans OBS, les chiffres défilent à chaque abonné en plus ou en moins, comme dans YouTube Studio.
2. La source OBS se recharge seule après une mise à jour du logiciel.

## Version 1.41.0
1. Nouvel installateur : mise à jour, réparation, désinstallation et retour en arrière en cas d'erreur.
2. Recherche de mises à jour signées, si la version publiée contient la clé.

## Version 1.40
1. Logiciel réécrit en C++, sans .NET, pour prendre moins de mémoire.
2. Réglages plus simples : une ligne par réglage.
