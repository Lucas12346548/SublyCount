# Changements

<!--
Seul fichier à modifier pour les notes de version. Il sert au logiciel (fenêtre "Quoi de neuf" et historique), à GitHub et à Discord.
Une version : "## Version 1.2.3", la plus récente en haut.
Cinq catégories, dans cet ordre : Nouveautés, Améliorations, Corrections de bugs, Performances, Interface. Une catégorie vide ne s'écrit pas.
Une modification : "- Titre : explication".
Chaque version est aussi écrite en anglais et en espagnol, dans langues/changements.en.md et langues/changements.es.md, avec les mêmes lignes dans le même ordre.
Les tests refusent la publication si le format est faux ou si la version du fichier VERSION manque.
-->

## Version 1.49.0
### Nouveautés
- Trois langues : tout SublyCount existe en français, en anglais et en espagnol. L'installateur, l'extension, l'aide et les notes de version aussi.
- Langue automatique : au premier lancement, SublyCount prend la langue de Windows. Si elle n'est pas disponible, il reste en français.
- Réglage Langue : choisis ta langue à la main dans les réglages, ou suis celle de Windows. Le changement est immédiat, sans redémarrer.
### Améliorations
- Nombres : le séparateur des milliers suit la langue, dans le logiciel et dans OBS. Le nombre exact ne change pas.
- YouTube Studio en espagnol : la lecture du compteur reconnaît aussi une page en espagnol.

## Version 1.48.0
### Nouveautés
- Notes de mise à jour : après une mise à jour, une petite fenêtre présente ce qui a changé. Elle s'affiche une seule fois par version.
- Historique des mises à jour : toutes les versions sont dans Réglages, ligne Mises à jour. Pas besoin d'internet.
### Corrections de bugs
- Pause OBS oubliée : le réglage "Afficher les nombres dans OBS" revenait tout seul après un redémarrage. Il est maintenant gardé, et l'état en pause s'affiche en haut.
- Chiffres du jour : au lancement, les chiffres de la veille s'affichaient comme ceux d'aujourd'hui jusqu'à la première lecture.
- Fenêtre choisie à la main : quitter SublyCount ou déconnecter le compte fermait toute la fenêtre du navigateur, avec tes autres onglets. Elle reste maintenant ouverte.
- Réouverture du navigateur : elle ne marchait pas si l'extension avait ouvert les pages, ou si le compte venait d'être connecté.
### Performances
- Animation cachée : elle continuait à tourner quand tu ouvrais les réglages pendant un changement de nombre.
- Place sur le disque : l'installateur téléchargé par une mise à jour est effacé au lancement suivant.

## Version 1.47.0
### Nouveautés
- Six navigateurs : Brave, Chrome, Edge, Opera, Vivaldi et Firefox sont trouvés par le registre Windows. Firefox est affiché comme non compatible.
- Réouverture du navigateur : s'il se ferme pendant que le logiciel tourne, il se rouvre tout seul, avec un délai qui augmente.
### Améliorations
- Coupures affichées : internet coupé et session Google expirée sont affichés clairement. Les pages reprennent après une coupure ou une sortie de veille.
- Moins de rechargements : une page Studio qui reçoit encore des données n'est plus rechargée pour vérification.
- Fermeture complète : tous les processus du logiciel s'arrêtent quand tu quittes, relais compris.
### Performances
- Fenêtre immédiate : elle s'affiche tout de suite avec le dernier nombre connu, marqué "mise à jour en cours". Le reste se prépare pendant ce temps.
- OBS plus léger : OBS reçoit un message seulement quand un nombre change, au lieu de demander trois fois par seconde.
- Lecture plus légère : un nouveau nombre arrive en moins d'une seconde. Le contrôle de la page passe à toutes les 3 secondes, avec moins de travail pour le navigateur.
- Aperçu et animation : l'aperçu fermé reprend une petite taille et rend sa mémoire. L'animation du nombre demande moins de calcul et s'arrête quand la fenêtre est réduite.

## Version 1.46.0
### Améliorations
- Nom du fichier : le fichier à télécharger porte maintenant le nom et la version, `SublyCount-1.46.0.exe`. La version est aussi écrite en haut de l'installateur.
- Journal : il note le temps du premier nombre à chaque lancement.
### Performances
- Démarrage plus court : le navigateur travaille avant même que la fenêtre s'affiche, et le premier nombre est confirmé deux fois plus vite.

## Version 1.45.0
### Corrections de bugs
- Fermer puis rouvrir : les pages reviennent tout de suite. L'extension les bloquait pendant 20 secondes.
- Relancer pendant la fermeture : relancer SublyCount pendant qu'il se ferme marche maintenant du premier coup.
- Démarrage sans réseau : les pages se rechargent toutes seules si le PC démarre sans internet.
### Performances
- Navigateur déjà ouvert : l'extension est prévenue dès que le logiciel démarre et la fenêtre s'intègre avant le chargement de YouTube Studio.
- Lecture du nombre : il est lu dès qu'il s'affiche, sans attendre la fin du chargement de la page.

## Version 1.44.0
### Performances
- Navigateur fermé : il s'ouvre tout de suite avec ta page, sans les 11 secondes d'attente.
- Pages YouTube Studio : elles entrent dans le logiciel pendant leur chargement, les deux en même temps.

## Version 1.43.3
### Améliorations
- Fenêtre de l'extension : elle dit maintenant que le nom du dernier abonné public est transmis au logiciel, sur ce PC.
- Page du projet : les images sont refaites avec la version actuelle.

## Version 1.43.2
### Améliorations
- Mise à jour automatique : activée avec les nouveautés 1.43. Installe la à la main une fois.

## Version 1.43.1
### Corrections de bugs
- Compteur en attente : après une mise à jour faite navigateur fermé, le compteur pouvait rester en attente. Le logiciel relance l'extension tout seul.

## Version 1.43.0
### Nouveautés
- Dernier abonné public : il s'affiche à la place de la dernière actualisation. L'extension 2.16 lit aussi la carte "Abonnés récents" de YouTube Studio.
### Interface
- Heure de lecture : elle passe sous le nombre.

## Version 1.42.1
### Nouveautés
- Mise à jour automatique : cette version est signée. Installe la à la main une fois, les suivantes seront proposées dans le logiciel.

## Version 1.42.0
### Nouveautés
- Animation dans OBS : les chiffres défilent à chaque abonné en plus ou en moins, comme dans YouTube Studio.
### Améliorations
- Source OBS : elle se recharge seule après une mise à jour du logiciel.

## Version 1.41.0
### Nouveautés
- Nouvel installateur : mise à jour, réparation, désinstallation et retour en arrière en cas d'erreur.
- Mises à jour signées : le logiciel les recherche, si la version publiée contient la clé.

## Version 1.40
### Performances
- Logiciel réécrit en C++ : il n'utilise plus .NET, pour prendre moins de mémoire.
### Interface
- Réglages plus simples : une ligne par réglage.
