# Step Seq

Plugin audio (VST3, AU et application Standalone) fait avec JUCE. C'est un séquenceur à pas avec deux modes :

- **Melodic** : séquenceur mélodique (hauteur, vélocité, durée de note par pas) + synthé intégré.
- **Drums** : boîte à rythmes 8 pistes × 16 pas avec sons synthétisés intégrés.

Dans les deux modes, le plugin envoie aussi les notes en **MIDI**, pour piloter un autre instrument.

## Compilation

Prérequis : macOS, Xcode, CMake ≥ 3.22, accès à internet (JUCE est téléchargé automatiquement au premier configure).

```bash
cmake -S . -B build -G Xcode
cmake --build build --config Release \
  --target StepSequencer_VST3 StepSequencer_AU StepSequencer_Standalone
```

Les fichiers sont créés dans `build/StepSequencer_artefacts/Release/` (`VST3/`, `AU/`, `Standalone/`).

## Installation

L'installation automatique est désactivée. Copie à la main :

```bash
cp -R "build/StepSequencer_artefacts/Release/VST3/Step Sequencer.vst3" ~/Library/Audio/Plug-Ins/VST3/
cp -R "build/StepSequencer_artefacts/Release/AU/Step Sequencer.component" ~/Library/Audio/Plug-Ins/Components/
```

Puis rescanne les plugins dans ta DAW. Dans Ableton, Logic ou Reaper, charge-le comme instrument.

Pour un essai rapide, lance l'app Standalone : « Free Run » est activé par défaut, donc la lecture démarre sans DAW.

## Utilisation

### Contrôles communs

| Contrôle | Rôle |
|---|---|
| Rate | Durée d'un pas : 1/4, 1/8, 1/16, 1/32, triolets 1/8T et 1/16T |
| Direction | Forward, Reverse, Ping-Pong, Random |
| Length | Nombre de pas utilisés (1 à 16) |
| Swing | Retarde les pas impairs |
| Volume | Volume du synthé intégré |
| Free Run | Joue sur une horloge interne quand la DAW est à l'arrêt |
| Synth | Active ou coupe le son intégré (utile pour ne garder que le MIDI) |

Le tempo et le démarrage/arrêt suivent la DAW.

### Mode Melodic

Quatre lignes par pas :

- **Pitch** : de −24 à +24 demi-tons autour de la note **Root**.
- **Velocity** : vélocité de la note.
- **Gate** : durée de la note dans le pas.
- **On** : active ou coupe le pas.

Clique ou glisse dans une ligne pour dessiner. Le bouton **Cutoff** règle le filtre du synthé.

### Mode Drums

Pistes : KICK, SNARE, CLAP, C-HAT, O-HAT, TOM, RIM, CRASH.

| Action | Effet |
|---|---|
| Clic sur un pas | off → normal → accent → off |
| Glisser | peint plusieurs pas |
| Alt + clic | ghost note (douce) |
| Clic droit | efface |
| Clic sur le nom d'une piste | joue le son (pad) |
| Bouton **M** | mute de la piste |
| Barre à droite du nom | niveau de la piste |
| Menu **Pattern** | Rock, House, Hip-Hop, Trap, Breakbeat, Randomize, Clear |

En mode Drums, les notes MIDI reçues jouent aussi le kit.

### Sortie MIDI des drums

Canal 10, map General MIDI :

| Piste | Note |
|---|---|
| Kick | 36 |
| Snare | 38 |
| Clap | 39 |
| Closed hat | 42 |
| Open hat | 46 |
| Tom | 45 |
| Rim | 37 |
| Crash | 49 |

## Structure du code

```
CMakeLists.txt          configuration JUCE / formats
Source/PluginProcessor  horloge, génération des notes, synthés, paramètres
Source/PluginEditor     interface (grilles, knobs, onglets)
```

Tous les réglages et les pas sont des paramètres JUCE : ils sont sauvegardés avec le projet de la DAW et automatisables.

## Limites connues

- Pas de ties ni de slides, pattern limité à 16 pas.
- En mode Melodic, le MIDI entrant est ignoré.
- Un hat fermé ne coupe pas le hat ouvert.
- Pas de pan ni de réglage de son par piste de drums (seulement le niveau).
