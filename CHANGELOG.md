# Impulse - historique des modifications

## 1.9.1 (25 déc. 2026)
- Une taille de fenêtre changée à la main (menu Plugin Size ou coin tiré à la souris) vaut tant que la session est ouverte, même si la fenêtre est fermée puis rouverte. Elle n'est plus enregistrée : à la réouverture du projet, la fenêtre est à la taille par défaut.

## 1.9.0 (25 déc. 2026)
- La fenêtre s'ouvre tout de suite à la bonne taille : la taille par défaut choisie, jamais une autre avant.
- Une taille changée dans une fenêtre (menu Plugin Size ou coin tiré à la souris) est gardée, à la taille exacte, et enregistrée avec le projet.
- Default Size : une taille par défaut pour ce plugin (This Plugin) ou pour tous les plugins NINE HANDS | DSP (All My Plugins). Le dernier choix gagne : il s'applique à toutes les fenêtres, dans tous les projets.
- Un preset rappelé ou une annulation ne change jamais la taille d'une fenêtre.

## 1.8.1 (25 déc. 2026)
- Le menu des presets s'ouvre centré sur la case du preset.
- Taille par défaut de la fenêtre : elle est gardée dans tous les cas (projet rouvert, chaîne ou preset rappelé), et les fenêtres déjà ouvertes la suivent.
- Réglages communs à toutes les fenêtres (taille par défaut, couleurs, dossiers) : ils ne peuvent plus se perdre.
- Menus communs avec une majuscule à chaque mot.

## 1.8.0 (25 déc. 2026)
- Alignement automatique de A et B (clic droit > Settings > Auto Align A / B, activé sur les nouvelles instances) : les deux IR arrivent en même temps, plus de son creux quand on mélange deux micros. Le décalage appliqué s'affiche sous les infos de l'IR et dans le clic droit de chaque IR. Les projets et presets existants gardent leur son tant qu'on ne l'active pas.
- A et B en opposition de polarité (ils s'annulent) : message dans la ligne d'état et dans le clic droit, il suffit d'appuyer sur Ø.
- Phase minimale pour les IR de baffle (Settings > Minimum Phase) : plus de retard au début de l'IR, mélanges sans creux.
- Longueur des IR réglable (Settings > IR Length : Full, 500, 200, 100, 50, 20 ms), avec fondu de fin : graves plus serrés et moins de charge processeur.
- Pente des filtres Low Cut / High Cut au choix : 12 ou 24 dB / octave (Settings > Filter Slope).
- Stereo Spread (Settings > Stereo Spread, automatisable) : A part vers la gauche et B vers la droite, pour un son plus large en stéréo.
- Export Blended IR... (clic droit) : le mélange A + B tel qu'on l'entend (niveaux, MIX, phase, alignement, VARIPHI, filtres, spread) dans un seul fichier .wav 48 kHz 24 bits, à charger dans n'importe quel chargeur d'IR ou multi-effet.
- Chargement des IR nettement plus rapide (surtout les reverbs longues et au changement de fréquence d'échantillonnage), même qualité.
- Noms des réglages avec une majuscule à chaque mot : Low Cut, High Cut, Phase Invert A / B.

## 1.7.7 (20 déc. 2026)
- Nom de fabricant « Nine Hands DSP » au lieu de « NINE HANDS | DSP » : REAPER range désormais le plugin dans le dossier « Nine Hands DSP » (il coupait l'ancien nom au « | » et affichait « NINE HANDS »). Les projets existants retrouvent le plugin normalement.

## 1.7.6 (18 dec. 2026)
- Bibliotheque (onglet Library) : largeur des colonnes reglable en tirant les deux separateurs verticaux (curseur systeme gauche-droite, trait d'accent fin au survol et pendant le glissement, rien d'autre de dessine). La colonne des IR prend la place qui reste (420 au moins), chaque colonne garde 170 au moins. Double-clic sur un separateur : largeurs d'origine. Largeurs retenues pour toutes les fenetres.

## 1.7.5 (18 dec. 2026)
- TONE3000 : ecoute avant chargement sur les tuiles d'IR (bouton lecture en haut a droite) : l'IR joue a la place du votre ; bandeau « Listening » avec KEEP (synchronise le tone et charge l'IR ecoute depuis le dossier d'IR) et STOP (l'IR d'avant revient). Fermer la bibliotheque arrete l'ecoute. Les IR ecoutes ne vont pas dans les recents.
- Tuiles TONE3000 : le texte ne deborde plus jamais de la tuile (titre, auteur, contenu limites a la tuile, quelle que soit la taille de la fenetre).
- Client TONE3000 commun avec Ampire 1.3.3 (requetes JSON, delais de reponse plus longs quand il le faut). La recherche par le son n'est pas proposee dans Impulse : TONE3000 ne la fait que sur les captures, pas sur les IR.

## 1.7.4 (17 dec. 2026)
- Reverbes longues sans craquement aux petites tailles de tampon (repris du plugin TONE3000 0.0.14) : une IR de plus de 1024 echantillons est coupee en deux. La tete est convoluee comme avant, la queue sur son propre thread, puis rajoutee exactement 1024 echantillons plus tard (meme resultat, sans latence ajoutee). Le thread audio finit lui-meme ce que le thread n'a pas eu le temps de faire : le son ne depend jamais du minutage. Gros blocs et rendu hors temps reel : tout est calcule directement.
- Fusion de la version GitHub (1.7.1, 19 nov. : IR introuvable retrouvee via la table de Session ou le dossier d'IR) et de la version locale du NAS (1.7.1 a 1.7.3, 30 nov. : bibliotheque d'IR affichee des l'ouverture, menus des champs de texte, taille par defaut, fermeture de REAPER).

## 1.7.1 (19 nov. 2026, GitHub)
- IR introuvable a l'ouverture d'un projet : retrouvee via la table de Session ou le dossier d'IR.

## 1.7.3 (30 nov. 2026)
- Fermeture de REAPER : Impulse ne bloque plus la fin du processus. Ses polices et menus ne sont plus liberes pendant le dechargement du plugin, et la liaison avec Ampire (mode stack) est retiree de REAPER quand le dernier Impulse disparait, plus pendant la fermeture.

## 1.7.2 (30 nov. 2026)
- Clic droit dans les champs de texte : meme menu que les autres clics droits du plugin, meme taille de fenetre et de police (avant : menu JUCE agrandi par le zoom de l'interface ou sans le design du plugin).
- Reprend la 1.7.1 (bibliotheque d'IR toujours analysee a l'ouverture).
- Taille de la fenetre : a chaque ouverture d'un projet, d'une chaine ou d'un preset, la fenetre s'ouvre a la taille par defaut choisie (clic droit > Plugin size > Default size). Une taille choisie pour une seule fenetre reste valable jusqu'a la fermeture de REAPER.

## 1.7.1 (30 nov. 2026)
- Bibliotheque d'IR : le dossier local s'affiche des l'ouverture, sans avoir a cliquer sur « Refresh ».
  Cause : la bibliotheque, commune aux fenetres, etait detruite a la fermeture de la derniere fenetre
  alors qu'un drapeau statique disait « deja analyse » : a la reouverture, elle restait vide.
  Correction : etat d'analyse porte par la bibliotheque (`ensureScanned`), relance a chaque ouverture
  si elle est vide, bibliotheque gardee en vie par le processeur, et affichage immediat du cache
  pendant l'analyse.

## 1.7.0 (17 nov. 2026)
- Fenetre de bibliotheque d'IR reprise d'Ampire (Library / TONE3000), menus style Octopus,
  correction du blocage a la fermeture (connexions TONE3000 annulees), texture et bevel alignes sur Ampire.
