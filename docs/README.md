# Documentation Winsight

Winsight est un plugin VST3 **analyseur-conseiller** pour FL Studio (Windows) :
il lit le son sans jamais le modifier, détecte tonalité et BPM, et recommande
des réglages de reverb synchronisés au tempo, à reporter à la main dans ta
propre reverb.

| Document | Contenu |
|---|---|
| [architecture.md](architecture.md) | Les 3 threads, les modules, les règles à ne jamais casser |
| [build.md](build.md) | Prérequis, build, workflow de dev UI avec hot reload, dépannage |
| [decisions.md](decisions.md) | Journal des décisions techniques et leurs raisons |
| [ui-bridge.md](ui-bridge.md) | Comment l'UI web parle au C++ (et pourquoi c'est fait comme ça) |
| [roadmap.md](roadmap.md) | Jalons M0→M4, état d'avancement, méthode de vérification |

Le plan d'architecture d'origine (approuvé le 2026-07-11) est résumé dans ces
pages ; `decisions.md` en trace les arbitrages.
