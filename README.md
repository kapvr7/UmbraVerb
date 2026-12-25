# Umbra Verb (VST3)

## Windows
1. Zainstaluj Visual Studio 2022 (workload „Programowanie aplikacji klasycznych w C++”), CMake i Git.
2. W folderze projektu:
       cmake -B build
       cmake --build build --config Release
3. Skopiuj `build/UmbraVerb_artefacts/Release/VST3/Umbra Verb.vst3` do `C:\Program Files\Common Files\VST3`.

## Bez instalowania narzędzi
Wrzuć cały folder (razem z `.github`) do repozytorium na GitHubie. W zakładce Actions pobierzesz gotową wtyczkę dla Windows i macOS.

JUCE ma własną licencję (AGPLv3 lub komercyjną) – sprawdź ją przed dystrybucją.
