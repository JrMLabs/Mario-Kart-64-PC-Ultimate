# Mario Kart 64 PC Ultimate — Windows et Android

Fork communautaire de **Mario Kart 64 PC Ultimate** de Ricky Gameplays, lui-même basé sur le portage **SpaghettiKart** de HarbourMasters et de ses contributeurs. [Fork de Ricky Gameplays](https://github.com/Ricky69Gameplays69Caballo/Mario-Kart-64-PC-Ultimate) · [SpaghettiKart](https://github.com/HarbourMasters/SpaghettiKart)

**Le portage Android natif est disponible en APK ARM64 de test** (Android 7.0 ou ultérieur). Une ROM US compatible de Mario Kart 64 est nécessaire au premier démarrage. [Télécharger l’APK dans les préversions](https://github.com/JrMLabs/Mario-Kart-64-PC-Ultimate/releases)

## Ajouts de ce fork

- Grilles de course jusqu’à **64 concurrents**, avec des CPU configurables et jusqu’à 16 joueurs locaux sur les modes compatibles.
- Intégration de personnages et voix supplémentaires et des **16 circuits Amped Up** en Grand Prix.
- Réglages détaillés des bonus, cumul de deux objets, réapparition immédiate des caisses en option et traînées pour les trois couleurs de carapaces.
- Bonus spéciaux comme le train, le Kamehameha et le Thwomp, ainsi que des variantes de carapaces et de bananes.

<details>
<summary>Captures d’écran du projet Ultimate</summary>

![Sélection des personnages](docs/screenshots/player-select-v097.png)
![Sélection des circuits Amped Up](docs/screenshots/amped-tracks.png)
![Course avec une grille étendue](docs/screenshots/large-race.png)

</details>

## Compiler avec GitHub Actions

Les workflows sont déclenchés manuellement. [Ouvrir GitHub Actions](https://github.com/JrMLabs/Mario-Kart-64-PC-Ultimate/actions)

| Plateforme | Étapes |
| --- | --- |
| **Android ARM64** | Sur `main`, lance **Generate port O2R** si aucun artefact récent n’est disponible. Lance ensuite **Android ARM64 test build** avec `android` comme branche source. L’APK est publié en préversion. |
| **Windows x64** | Lance **Windows Validation** en sélectionnant la branche `windows` dans **Run workflow**. Télécharge l’artefact **Mario-Kart-64-Ultimate-Windows-x64**, décompresse-le et lance `Spaghettify.exe`. |

## Compiler sur Windows avec Visual Studio

Installe le module **Développement Desktop en C++** (MSVC, SDK Windows et outils CMake), ainsi que Git et Python 3.12. Visual Studio 2026 nécessite CMake 4.2 ou ultérieur pour générer la solution. Dans **Developer PowerShell for VS 2026**, exécute les commandes suivantes.

```powershell
git -c core.autocrlf=false clone --recurse-submodules -b windows https://github.com/JrMLabs/Mario-Kart-64-PC-Ultimate.git
cd Mario-Kart-64-PC-Ultimate
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DCMAKE_BUILD_TYPE=Release -DENABLE_VCPKG=ON
cmake --build build --config Release --target GenerateO2R --parallel 3
cmake --build build --config Release --target Spaghettify --parallel 3
Copy-Item .\build\spaghetti.o2r .\build\Release\
```

Avec **Visual Studio 2022**, remplace le générateur par `"Visual Studio 17 2022"` et ajoute `-T v143` à la commande de configuration. Tu peux aussi ouvrir la solution **Spaghettify** générée dans `build` et compiler en **Release | x64** depuis Visual Studio.

L’exécutable est dans `build\Release`. Pour retrouver les personnages, les voix et Amped Up, copie le dossier `mods` d’un paquet Windows produit par GitHub Actions à côté de l’exécutable. [Guide Windows](https://github.com/JrMLabs/Mario-Kart-64-PC-Ultimate/blob/windows/docs/WINDOWS.md)

## Crédits

- [Ricky Gameplays](https://www.youtube.com/@Ricky_Gameplays-Caballo) — fork Ultimate et intégration des mods.
- [HarbourMasters and SpaghettiKart contributors](https://github.com/HarbourMasters/SpaghettiKart) — original PC port and engine.
- [Mario Kart 64 - Amped Up](https://gamebanana.com/mods/613207) — Litronom.
- [Dragon Ball Kart 64](https://n64squid.com/homebrew/roms/dragon-ball-kart-64/) — ImmaVegeta.
- [Mario Kart 64 Deluxe](https://gamebanana.com/mods/336637) — Reset.TV and contributors.
- [Pokémon Kart 64](https://gamebanana.com/mods/604826) — shrugboat.
- [GTA San Andreas Kart 2.0](https://gamebanana.com/mods/553919) — TokattaMusic; shared by snipertf22014.
- [Simpson Kart 64](https://gamebanana.com/mods/553917) — Smashedbrothersgaming.
- [Slasher Kart 64](https://gamebanana.com/mods/553911) — smashedbrothers7.
- [Evangelion Kart 64](https://gamebanana.com/mods/644048).
- [Evangelion Kart 64: Rebuild Edition](https://gamebanana.com/mods/644053) — Arian Ventura.
- [Angry Birds Kart 64](https://gamebanana.com/mods/644055) — Arian Ventura.
