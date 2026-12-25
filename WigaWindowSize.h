#pragma once
#include <juce_core/juce_core.h>
#include "NineHandsFolder.h"
#include "NineHandsSettings.h"

// NINE HANDS | DSP : dossier de l'utilisateur du plugin (taille par defaut des nouvelles fenetres, couleur,
// dossier des IR, presets), commun a toutes ses instances :
//   Windows : %APPDATA%\NINE HANDS DSP\<Plugin>\
//   macOS   : ~/Library/Application Support/NINE HANDS DSP/<Plugin>/
// La marque s'appelait Studio Wiga : au premier lancement, l'ancien dossier « Studio Wiga/<Plugin> » est recopie
// (reglages et presets conserves).
namespace WigaWindowSize
{
    inline juce::File folder (const juce::String& plugin)
    {
        const auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
        const auto dir = base.getChildFile ("NINE HANDS DSP").getChildFile (plugin);
        if (! dir.isDirectory())
        {
            const auto old = base.getChildFile (nhd::folderName()).getChildFile (plugin);
            if (old.isDirectory()) old.copyDirectoryTo (dir);
        }
        return dir;
    }

    inline juce::File file (const juce::String& plugin) { return folder (plugin).getChildFile ("settings.xml"); }

    // indice de la taille par defaut (0 si rien n'a ete choisi)
    inline int defaultIndex (const juce::String& plugin, int numSizes)
    {
        return juce::jlimit (0, juce::jmax (0, numSizes - 1), NineHandsSettings::getInt (file (plugin), "defaultSize", 0));
    }

    inline void setDefaultIndex (const juce::String& plugin, int idx)
    {
        NineHandsSettings::setInt (file (plugin), "defaultSize", juce::jmax (0, idx));
    }
}
