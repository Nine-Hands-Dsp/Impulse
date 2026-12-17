# Impulse - historique des modifications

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
