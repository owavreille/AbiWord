# Plan de retrait de GTK 3 (AbiWord 3.1+)

Depuis le basculement par défaut sur **GTK 4.12+** (`-Dgtk4=true`, `-DGTK_DISABLE_DEPRECATED`, `-DGDK_DISABLE_DEPRECATED`) et la publication du paquet `.deb` Linux GTK 4, l'option `-Dgtk4=false` (GTK 3.24 + `libgoffice`) est officiellement **dépréciée**.

Ce document planifie le retrait complet du support GTK 3 dès que la branche GTK 4 aura été validée en production.

## 1. Critères de déclenchement (validation production GTK 4)

Avant d'exécuter les lots de suppression ci-dessous :

- [ ] Au moins une release publiée du `.deb` GTK 4 validée sans régression bloquante (Wayland & XWayland, impression, dialogues, glisser-déposer, thèmes clair/sombre, HiDPI 150 %/200 %).
- [ ] Jobs CI `test-sanitizers` (ASan/UBSan) et `test-fuzz` (libFuzzer) migrés sur GTK 4 et stables au vert.
- [ ] Décision actée sur l'abandon définitif de `libgoffice-0.10` (sans portage GTK 4 amont).

## 2. Inventaire actuel de la dette GTK 3 (604 `GTK_CHECK_VERSION`)

| Module | Occurrences `GTK_CHECK_VERSION` | Principales cibles |
| --- | ---: | --- |
| `src/wp/ap/` | 262 | Dialogues `ap_UnixDialog_*`, `ap_UnixFrame*`, `ap_UnixRuler`, `ap_UnixStatusBar`, `abiwidget.cpp` |
| `src/af/xap/` | 225 | `xap_Gtk4Compat.h`, `xap_UnixDialogHelper`, `xap_UnixFrameImpl`, `xap_UnixDlg_*`, `xap_GtkComboBoxHelpers` |
| `plugins/collab/core/` | 44 | Dialogues de collaboration GTK (`ap_UnixDialog_Collaboration*`) |
| `src/af/ev/` | 35 | `ev_UnixMenu*`, `ev_UnixToolbar*`, `ev_UnixKeyboard`, `ev_UnixMouse` |
| `src/af/gr/` | 22 | `gr_UnixCairoGraphics`, `gr_UnixImage` |
| `src/text/fmt/` | 10 | `fv_UnixInlineImage`, `fv_UnixVisualDragText`, `fv_UnixFrameEdit` |
| `src/wp/test/` | 2 | `fuzz_import.cpp`, `test_main.cpp` |
| `src/af/util/` | 2 | Helpers utilitaires GTK |
| `plugins/llm/xp/` | 2 | Dialogue assistant LLM GTK |
| **Total** | **604** | |

Éléments annexes à nettoyer :
- 2 `GtkComboBox` résiduels dans `src/wp/ap/gtk/ap_UnixDialog_Replace.ui` (déjà remplacés à l'exécution par `AbiEntryCombo`).
- 43 fichiers `.ui` encore stockés au format GTK 3 et convertis au build par `tools/gtk4/convert_ui_3to4.py`.
- Dépendances `gtk+-3.0`, `gtk+-unix-print-3.0`, `libgoffice-0.10` et option `gtk4` dans `meson.build` / `meson_options.txt`.

## 3. Séquence de retrait recommandée (5 lots)

1. **Lot A — CI 100 % GTK 4**
   - Migrer `test-sanitizers` et `test-fuzz` dans `.github/workflows/ci.yml` de `gtk3-devel` + `-Dgtk4=false` vers `gtk4-devel` (sans `goffice-devel`).
   - Vérifier la stabilité ASan/UBSan et libFuzzer sous GTK 4.
2. **Lot B — Fichiers `.ui` GTK 4 natifs**
   - Convertir définitivement les 43 `.ui` en GTK 4 dans `src/` et `plugins/` (y compris le remplacement des 2 `GtkComboBox` dans `ap_UnixDialog_Replace.ui`).
   - Supprimer la passe de conversion dynamique dans `src/meson.build` et retirer `tools/gtk4/convert_ui_3to4.py`.
3. **Lot C — Suppression des branches GTK 3 dans `src/af/` et `src/text/`**
   - Supprimer les blocs `#if !GTK_CHECK_VERSION(4, ...)` et simplifier `xap_Gtk4Compat.h` (~294 occurrences).
4. **Lot D — Suppression des branches GTK 3 dans `src/wp/` et `plugins/`**
   - Nettoyer `src/wp/ap/gtk/`, `src/wp/test/`, `plugins/collab/` et `plugins/llm/` (~310 occurrences).
5. **Lot E — Retrait de l'option `gtk4` et de `libgoffice`**
   - Supprimer l'option `gtk4` de `meson_options.txt`, retirer les branches `else` GTK 3 / `have_goffice` de `meson.build` et `src/meson.build`, et mettre à jour `README.md`.
