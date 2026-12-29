# Changements

<!--
Seul fichier à modifier pour les notes de version. Il sert au logiciel (fenêtre "Quoi de neuf" et historique), à GitHub et à Discord.
Une version : "## Version 1.2.3", la plus récente en haut.
Cinq catégories, dans cet ordre : Nouveautés, Améliorations, Corrections de bugs, Performances, Interface. Une catégorie vide ne s'écrit pas.
Une modification : "- Titre : explication".
Les tests refusent la publication si le format est faux ou si la version du fichier VERSION manque.
-->

## Version 1.55.0
### Améliorations
- Toutes les tailles : la fenêtre s'adapte du petit écran à la 4K et à l'écran vertical. Elle descend maintenant jusqu'à 380 x 400, contre 860 x 560 avant.
- Échelle de Windows : à 125, 150 ou 200 %, le logiciel suit le réglage de ton écran et reste net. Avant, il restait tout petit.
- Fenêtres secondaires : elles prennent la même taille que le logiciel et tiennent toujours entières dans l'écran.
### Performances
- Dessin par bandes : un écran 4K ne demande pas plus de mémoire de dessin qu'une petite fenêtre.
### Interface
- Petite fenêtre : les cases deviennent des lignes, les boutons se rangent en grille et les réglages défilent.

## Version 1.54.0
### Nouveautés
- Bouton « Comment faire ? » : dans la fenêtre de connexion, il montre en trois étapes et en images où trouver ton lien YouTube Studio, puis il le colle.

## Version 1.53.0
### Interface
- Fenêtre de connexion : refaite avec des cartes arrondies. Chaque navigateur a son icône et se choisit d'un clic, et un bouton colle le lien de ta page YouTube Studio.
- Fenêtre « Extension du navigateur » : refaite avec trois cartes. Chaque étape a un dessin de l'écran, avec l'endroit où cliquer entouré en rouge.

## Version 1.52.0
### Corrections de bugs
- Fermer puis relancer aussitôt : le port d'OBS pouvait être encore pris, et OBS ne recevait plus rien. Le logiciel le redemande maintenant tout seul.
### Performances
- Dessin de la fenêtre : les cases, les boutons et les panneaux se remplissent par lignes entières. Les réglages et les notes de version s'affichent avec bien moins de calcul.
### Interface
- Boutons : tous carrés avec des coins arrondis, la même forme partout, aussi dans la fenêtre de l'extension.
- Compte 1 et Compte 2 : réunis dans un seul bloc, le compte affiché est en rouge.
- Texte des boutons : un peu plus grand.
- Fenêtre « Extension du navigateur » : plus haute, le texte a la place de s'afficher en entier.

## Version 1.51.0
### Améliorations
- Dernier abonné : le logiciel lit la liste complète de YouTube Studio, avec la date de chaque abonné, et prend le plus récent.
- Dernier abonné : la case change à chaque nouvel abonné. Elle affiche "Nouvel abonné" avec l'heure, puis le nom si YouTube le donne.
### Corrections de bugs
- Dernier abonné : un ancien nom pouvait rester affiché ou revenir à la place du plus récent.
- Abonnés à la suite : la lecture du nom était repoussée tant que des abonnés arrivaient.
- Fenêtre de l'extension : un clic sur un bouton pouvait se perdre si un nouveau nombre arrivait au même moment.
### Interface
- Fenêtre de l'extension : refaite dans le style du logiciel, noir et rouge, avec le logo, des cartes et des boutons arrondis.
- Infos utiles : la fenêtre de l'extension montre l'évolution du jour et le dernier abonné de chaque chaîne.

## Version 1.50.0
### Interface
- Fenêtre « Liens OBS » : refaite avec des cartes et des champs arrondis, les réglages OBS en haut et le nombre d'abonnés à côté de chaque lien.

## Version 1.49.0
### Corrections de bugs
- Appuis répétés : la même fenêtre pouvait s'ouvrir plusieurs fois l'une sur l'autre et garder de la mémoire.
- Lancements répétés : plusieurs clics sur l'icône laissaient des copies cachées du logiciel pendant 8 secondes.
- Compte déconnecté : une minute après, sa page YouTube Studio revenait toute seule en onglet épinglé dans le navigateur. Elle ne revient plus.
- Heure du PC corrigée en arrière : le nombre restait bloqué jusqu'à ce que l'heure soit rattrapée. Il suit maintenant tout de suite.
- Coupure de courant : un fichier de réglages abîmé faisait perdre les comptes liés. SublyCount reprend sa copie du dernier démarrage.
- Changement de chaîne : le nombre de l'ancienne chaîne restait affiché en attendant celui de la nouvelle.
- Mise à jour de l'extension : elle pouvait se recharger avant la fin de la copie de ses fichiers, puis garder l'ancienne version.
### Performances
- OBS plus rapide : le dernier nombre connu s'affiche dès le lancement, sans attendre YouTube Studio.
- Fermer puis relancer : le logiciel s'ouvre tout de suite, sans attendre la fin de la fermeture.
- Page rouverte : elle entre dans le logiciel dès qu'elle apparaît.
- Recherche de mise à jour : elle se refait toutes les 6 heures si le logiciel reste ouvert.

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
