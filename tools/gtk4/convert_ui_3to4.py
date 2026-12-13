#!/usr/bin/env python3
"""Convert GtkBuilder .ui files from GTK 3 to GTK 4.

Supports either converting a single .ui file or generating a GTK 4
gresource XML + converted .ui tree from src/wp/main/gtk/resources.xml.
"""

from __future__ import annotations

import argparse
import os
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

STOCK_LABELS = {
    "gtk-about": "_About",
    "gtk-add": "_Add",
    "gtk-apply": "_Apply",
    "gtk-bold": "_Bold",
    "gtk-cancel": "_Cancel",
    "gtk-clear": "_Clear",
    "gtk-close": "_Close",
    "gtk-copy": "_Copy",
    "gtk-cut": "Cu_t",
    "gtk-delete": "_Delete",
    "gtk-edit": "_Edit",
    "gtk-execute": "_Execute",
    "gtk-find": "_Find",
    "gtk-find-and-replace": "Find and _Replace",
    "gtk-go-back": "_Back",
    "gtk-go-down": "_Down",
    "gtk-go-forward": "_Forward",
    "gtk-go-up": "_Up",
    "gtk-help": "_Help",
    "gtk-info": "_Info",
    "gtk-italic": "_Italic",
    "gtk-jump-to": "_Jump to",
    "gtk-new": "_New",
    "gtk-no": "_No",
    "gtk-ok": "_OK",
    "gtk-open": "_Open",
    "gtk-paste": "_Paste",
    "gtk-preferences": "_Preferences",
    "gtk-print": "_Print",
    "gtk-quit": "_Quit",
    "gtk-redo": "_Redo",
    "gtk-refresh": "_Refresh",
    "gtk-remove": "_Remove",
    "gtk-revert-to-saved": "_Revert",
    "gtk-save": "_Save",
    "gtk-save-as": "Save _As",
    "gtk-select-all": "Select _All",
    "gtk-select-color": "_Color",
    "gtk-select-font": "_Font",
    "gtk-spell-check": "_Spell Check",
    "gtk-stop": "_Stop",
    "gtk-underline": "_Underline",
    "gtk-undo": "_Undo",
    "gtk-yes": "_Yes",
}

STOCK_ICONS = {
    "gtk-about": "help-about",
    "gtk-add": "list-add",
    "gtk-apply": "emblem-ok-symbolic",
    "gtk-cancel": "process-stop",
    "gtk-clear": "edit-clear",
    "gtk-close": "window-close",
    "gtk-copy": "edit-copy",
    "gtk-cut": "edit-cut",
    "gtk-delete": "edit-delete",
    "gtk-edit": "document-edit",
    "gtk-execute": "system-run",
    "gtk-find": "edit-find",
    "gtk-find-and-replace": "edit-find-replace",
    "gtk-go-back": "go-previous",
    "gtk-go-down": "go-down",
    "gtk-go-forward": "go-next",
    "gtk-go-up": "go-up",
    "gtk-help": "help-browser",
    "gtk-info": "dialog-information",
    "gtk-jump-to": "go-jump",
    "gtk-new": "document-new",
    "gtk-open": "document-open",
    "gtk-paste": "edit-paste",
    "gtk-preferences": "preferences-system",
    "gtk-print": "document-print",
    "gtk-quit": "application-exit",
    "gtk-redo": "edit-redo",
    "gtk-refresh": "view-refresh",
    "gtk-remove": "list-remove",
    "gtk-revert-to-saved": "document-revert",
    "gtk-save": "document-save",
    "gtk-save-as": "document-save-as",
    "gtk-select-all": "edit-select-all",
    "gtk-spell-check": "tools-check-spelling",
    "gtk-stop": "process-stop",
    "gtk-undo": "edit-undo",
}

REMOVED_PROPS = {
    "border-width",
    "can-default",
    "draw-indicator",
    "has-default",
    "has-focus",
    "image",
    "image-position",
    "invisible-char",
    "label-yalign",
    "layout-style",
    "receives-default",
    "rules-hint",
    "single-line-mode",
    "type-hint",
    "use-action-appearance",
    "use-stock",
    "window-position",
    "xpad",
    "xscale",
    "ypad",
    "yscale",
}

RENAMED_PROPS = {
    "margin-left": "margin-start",
    "margin-right": "margin-end",
}

CLASS_MAP = {
    "GtkButtonBox": "GtkBox",
    "GtkRadioButton": "GtkCheckButton",
    "GtkAlignment": "GtkBox",
    "GtkEventBox": "GtkBox",
    "GtkColorButton": "GtkColorDialogButton",
    "GtkComboBoxText": "GtkDropDown",
}

# Propriétés de GtkTreeView absentes de GtkListView. « model » y désigne
# un GtkTreeModel, pas le GtkSelectionModel attendu par GtkListView.
# Les propriétés GtkScrollable (hscroll-policy, vscroll-policy, …) restent.
TREEVIEW_ONLY_PROPS = {
    "activate-on-single-click",
    "enable-grid-lines",
    "enable-search",
    "enable-tree-lines",
    "expander-column",
    "fixed-height-mode",
    "headers-clickable",
    "headers-visible",
    "hover-expand",
    "hover-selection",
    "level-indentation",
    "model",
    "reorderable",
    "rubber-banding",
    "rules-hint",
    "search-column",
    "show-expanders",
    "tooltip-column",
}

XALIGN_ALLOWED = {"GtkLabel", "GtkEntry", "GtkSpinButton", "GtkCellRendererText", "GtkCellRendererToggle"}
YALIGN_ALLOWED = {"GtkLabel", "GtkCellRendererText", "GtkCellRendererToggle"}

GRID_LAYOUT_MAP = {
    "left-attach": "column",
    "top-attach": "row",
    "width": "column-span",
    "height": "row-span",
}


def norm_prop(name: str) -> str:
    return name.replace("_", "-")


def is_truthy(val: str | None) -> bool:
    if val is None:
        return False
    return val.strip().lower() in {"1", "true", "yes"}


def get_prop(obj: ET.Element, prop_name: str) -> ET.Element | None:
    target = norm_prop(prop_name)
    for p in obj.findall("property"):
        if norm_prop(p.attrib.get("name", "")) == target:
            return p
    return None


def set_prop(obj: ET.Element, prop_name: str, value: str, translatable: bool = False) -> None:
    existing = get_prop(obj, prop_name)
    if existing is not None:
        existing.text = value
        return
    p = ET.Element("property", {"name": prop_name})
    if translatable:
        p.attrib["translatable"] = "yes"
    p.text = value
    # Insert before first child/signal/etc.
    insert_idx = 0
    for idx, child in enumerate(list(obj)):
        if child.tag == "property":
            insert_idx = idx + 1
    obj.insert(insert_idx, p)


def collect_stock_images(root: ET.Element) -> dict[str, str]:
    """Map top-level GtkImage ids to their icon-name."""
    mapping: dict[str, str] = {}
    for obj in root.findall("object"):
        if obj.attrib.get("class") == "GtkImage" and "id" in obj.attrib:
            stock_p = get_prop(obj, "stock")
            icon_p = get_prop(obj, "icon-name")
            if icon_p is not None and icon_p.text:
                mapping[obj.attrib["id"]] = icon_p.text.strip()
            elif stock_p is not None and stock_p.text:
                stock_id = stock_p.text.strip()
                mapping[obj.attrib["id"]] = STOCK_ICONS.get(stock_id, stock_id)
    return mapping


def convert_menubar_to_gmenu(root: ET.Element, menubar_obj: ET.Element) -> None:
    """Convert a GtkMenuBar object into a GtkPopoverMenuBar + top-level <menu>."""
    mb_id = menubar_obj.attrib.get("id", "menubar")
    menu_id = f"{mb_id}_model"
    menu_el = ET.Element("menu", {"id": menu_id})

    for child in list(menubar_obj):
        if child.tag != "child":
            continue
        mi = child.find("object")
        if mi is None:
            continue
        sub = ET.SubElement(menu_el, "submenu")
        lbl = get_prop(mi, "label")
        if lbl is not None and lbl.text:
            attr = ET.SubElement(sub, "attribute", {"name": "label"})
            if lbl.attrib.get("translatable"):
                attr.attrib["translatable"] = lbl.attrib["translatable"]
            attr.text = lbl.text

        for sub_ch in mi.findall("child"):
            menu_obj = sub_ch.find("object")
            if menu_obj is None:
                continue
            for item_ch in menu_obj.findall("child"):
                item_obj = item_ch.find("object")
                if item_obj is None:
                    continue
                item_el = ET.SubElement(sub, "item")
                ilbl = get_prop(item_obj, "label")
                if ilbl is not None and ilbl.text:
                    a = ET.SubElement(item_el, "attribute", {"name": "label"})
                    if ilbl.attrib.get("translatable"):
                        a.attrib["translatable"] = ilbl.attrib["translatable"]
                    a.text = ilbl.text
                iact = get_prop(item_obj, "action-name")
                if iact is not None and iact.text:
                    a = ET.SubElement(item_el, "attribute", {"name": "action"})
                    a.text = iact.text
        menubar_obj.remove(child)

    menubar_obj.attrib["class"] = "GtkPopoverMenuBar"
    set_prop(menubar_obj, "menu-model", menu_id)
    # Insert <menu> right after <requires>
    insert_pos = 0
    for idx, el in enumerate(list(root)):
        if el.tag == "requires":
            insert_pos = idx + 1
    root.insert(insert_pos, menu_el)


def convert_dialog_to_window(obj: ET.Element) -> None:
    """Convert a GtkDialog object into a native GtkWindow with AbiWord action tags."""
    obj.attrib["class"] = "GtkWindow"

    action_map: dict[str, tuple[str, bool]] = {}
    for aw_group in list(obj.findall("action-widgets")):
        for aw in aw_group.findall("action-widget"):
            wid = (aw.text or "").strip()
            resp = aw.attrib.get("response", "0").strip()
            is_def = is_truthy(aw.attrib.get("default"))
            if wid:
                action_map[wid] = (resp, is_def)
        obj.remove(aw_group)

    vbox_obj: ET.Element | None = None
    for child in list(obj.findall("child")):
        internal = child.attrib.get("internal-child")
        if internal in {"vbox", "content_area"}:
            del child.attrib["internal-child"]
            vbox_obj = child.find("object")
            break

    if vbox_obj is not None:
        set_prop(vbox_obj, "name", "abi-content-area")
        action_child: ET.Element | None = None
        for vchild in list(vbox_obj.findall("child")):
            if vchild.attrib.get("internal-child") == "action_area":
                del vchild.attrib["internal-child"]
                action_child = vchild
                break
        if action_child is not None:
            action_obj = action_child.find("object")
            if action_obj is not None:
                set_prop(action_obj, "name", "abi-action-area")
                set_prop(action_obj, "halign", "end")
                set_prop(action_obj, "spacing", "6")
                set_prop(action_obj, "margin-top", "6")
            # Move action_area to the bottom (Glade puts it first with pack-type=end)
            vbox_obj.remove(action_child)
            vbox_obj.append(action_child)
        else:
            ac = ET.SubElement(vbox_obj, "child")
            ao = ET.SubElement(ac, "object", {"class": "GtkBox"})
            set_prop(ao, "name", "abi-action-area")
            set_prop(ao, "orientation", "horizontal")
            set_prop(ao, "spacing", "6")
            set_prop(ao, "halign", "end")
            set_prop(ao, "margin-top", "6")

    if action_map:
        for desc in obj.findall(".//object"):
            oid = desc.attrib.get("id", "")
            if oid in action_map:
                resp, is_def = action_map[oid]
                hd = get_prop(desc, "has-default")
                if hd is not None and is_truthy(hd.text):
                    is_def = True
                prefix = "abi-resp-default:" if is_def else "abi-resp:"
                set_prop(desc, "name", f"{prefix}{resp}")


def convert_tree_view(obj: ET.Element) -> None:
    """GtkTreeView → GtkListView. L'id est conservé.

    Colonnes, cell renderers et GtkTreeSelection ne sont pas des enfants
    valides d'un GtkListView : gtk4-builder-tool les refuse.
    """
    obj.attrib["class"] = "GtkListView"
    for child in list(obj.findall("child")):
        obj.remove(child)
    for prop in list(obj.findall("property")):
        if norm_prop(prop.attrib.get("name", "")) in TREEVIEW_ONLY_PROPS:
            obj.remove(prop)


def convert_object(root: ET.Element, obj: ET.Element, stock_images: dict[str, str]) -> None:
    cls = obj.attrib.get("class", "")

    if cls == "GtkMenuBar":
        convert_menubar_to_gmenu(root, obj)
        cls = "GtkPopoverMenuBar"

    if cls == "GtkDialog":
        convert_dialog_to_window(obj)
        cls = "GtkWindow"

    if cls == "GtkComboBox":
        # has-entry : combo éditable, on le laisse en GtkComboBox.
        # gtk4-builder-tool n'accepte pas un type maison à la place.
        has_entry_p = get_prop(obj, "has-entry")
        if has_entry_p is None or not is_truthy(has_entry_p.text):
            cls = "GtkDropDown"
            obj.attrib["class"] = "GtkDropDown"
            for ch in list(obj.findall("child")):
                obj.remove(ch)

    if cls == "GtkTreeView":
        convert_tree_view(obj)
        cls = "GtkListView"

    if cls in CLASS_MAP:
        cls = CLASS_MAP[cls]
        obj.attrib["class"] = cls

    if cls == "GtkColorDialogButton":
        if get_prop(obj, "dialog") is None:
            dlg_prop = ET.Element("property", {"name": "dialog"})
            ET.SubElement(dlg_prop, "object", {"class": "GtkColorDialog"})
            obj.insert(0, dlg_prop)
        for sig in list(obj.findall("signal")):
            if norm_prop(sig.attrib.get("name", "")) == "color-set":
                obj.remove(sig)

    if cls == "GtkDropDown":
        for p in list(obj.findall("property")):
            if norm_prop(p.attrib.get("name", "")) in {"entry-text-column", "id-column", "has-entry", "active", "active-id"}:
                obj.remove(p)
        if get_prop(obj, "model") is None:
            m_prop = ET.Element("property", {"name": "model"})
            ET.SubElement(m_prop, "object", {"class": "GtkStringList"})
            obj.insert(0, m_prop)

    # Handle GtkButton use-stock & image
    if cls in {"GtkButton", "GtkToggleButton"}:
        use_stock_p = get_prop(obj, "use-stock")
        label_p = get_prop(obj, "label")
        if use_stock_p is not None and is_truthy(use_stock_p.text) and label_p is not None and label_p.text:
            stock_id = label_p.text.strip()
            if stock_id in STOCK_LABELS:
                label_p.text = STOCK_LABELS[stock_id]
                set_prop(obj, "use-underline", "1")
        image_p = get_prop(obj, "image")
        if image_p is not None and image_p.text and label_p is None:
            icon_name = stock_images.get(image_p.text.strip())
            if icon_name:
                set_prop(obj, "icon-name", icon_name)

    # Convert alignment paddings into margins
    pad_map = {
        "top-padding": "margin-top",
        "bottom-padding": "margin-bottom",
        "left-padding": "margin-start",
        "right-padding": "margin-end",
    }

    for prop in list(obj.findall("property")):
        raw_name = prop.attrib.get("name", "")
        name = norm_prop(raw_name)

        if name in pad_map:
            prop.attrib["name"] = pad_map[name]
            continue

        if name in RENAMED_PROPS:
            prop.attrib["name"] = RENAMED_PROPS[name]
            continue

        if name == "visible" and is_truthy(prop.text):
            obj.remove(prop)
            continue

        if name == "stock":
            if cls == "GtkImage" and prop.text:
                stock_id = prop.text.strip()
                prop.attrib["name"] = "icon-name"
                prop.text = STOCK_ICONS.get(stock_id, stock_id)
            else:
                obj.remove(prop)
            continue

        if name == "shadow-type":
            if cls == "GtkScrolledWindow":
                prop.attrib["name"] = "has-frame"
                prop.text = "0" if (prop.text or "").strip().lower() == "none" else "1"
            else:
                obj.remove(prop)
            continue

        if name == "xalign" and cls not in XALIGN_ALLOWED:
            obj.remove(prop)
            continue

        if name == "yalign" and cls not in YALIGN_ALLOWED:
            obj.remove(prop)
            continue

        # GTK 4 ne garde « inconsistent » que sur GtkCheckButton
        # (les GtkRadioButton ont déjà été réécrits dans cette classe).
        if name == "inconsistent" and cls != "GtkCheckButton":
            obj.remove(prop)
            continue

        if name == "border-width":
            # GTK 3 : marge intérieure. GTK 4 : marges du widget.
            # Sur une fenêtre, la marge va au contenu, un peu plus large
            # que les 5 px d'origine qui collaient le texte au bord.
            raw = (prop.text or "0").strip()
            try:
                bw = int(raw)
            except ValueError:
                bw = 0
            obj.remove(prop)
            if bw > 0:
                target = obj
                amount = bw
                if cls == "GtkWindow":
                    amount = max(bw, 12)
                    for ch in obj.findall("child"):
                        child_obj = ch.find("object")
                        if child_obj is None:
                            continue
                        nm = get_prop(child_obj, "name")
                        if nm is not None and (nm.text or "").strip() == "abi-content-area":
                            target = child_obj
                            break
                for side in ("margin-top", "margin-bottom", "margin-start", "margin-end"):
                    existing = get_prop(target, side)
                    current = 0
                    if existing is not None:
                        try:
                            current = int((existing.text or "0").strip())
                        except ValueError:
                            current = 0
                    if current < amount:
                        set_prop(target, side, str(amount))
            continue

        if name in REMOVED_PROPS:
            obj.remove(prop)
            continue

        # Normalize underscores in property names for cleaner GTK 4 output
        if raw_name != name:
            prop.attrib["name"] = name

    # Determine box orientation for packing expansion transfer
    box_orientation = "horizontal"
    if cls == "GtkBox":
        orient_p = get_prop(obj, "orientation")
        if orient_p is not None and orient_p.text:
            box_orientation = orient_p.text.strip().lower()

    # Process children and <packing>
    for child in list(obj.findall("child")):
        internal = child.attrib.get("internal-child")
        if cls == "GtkDialog" and internal == "vbox":
            child.attrib["internal-child"] = "content_area"

        child_obj = child.find("object")
        packing = child.find("packing")

        if packing is not None:
            if cls == "GtkGrid" and child_obj is not None:
                layout_el = ET.Element("layout")
                for pk_prop in packing.findall("property"):
                    pk_name = norm_prop(pk_prop.attrib.get("name", ""))
                    if pk_name in GRID_LAYOUT_MAP:
                        lp = ET.SubElement(layout_el, "property", {"name": GRID_LAYOUT_MAP[pk_name]})
                        lp.text = pk_prop.text
                if len(layout_el) > 0:
                    child_obj.append(layout_el)
            elif cls == "GtkBox" and child_obj is not None:
                for pk_prop in packing.findall("property"):
                    pk_name = norm_prop(pk_prop.attrib.get("name", ""))
                    if pk_name == "expand" and is_truthy(pk_prop.text):
                        exp_prop = "vexpand" if box_orientation == "vertical" else "hexpand"
                        if get_prop(child_obj, exp_prop) is None:
                            set_prop(child_obj, exp_prop, "1")
            child.remove(packing)

        if child_obj is not None:
            convert_object(root, child_obj, stock_images)


def convert_ui_file(src_path: Path, dst_path: Path) -> None:
    tree = ET.parse(src_path)
    root = tree.getroot()

    for req in root.findall("requires"):
        if req.attrib.get("lib") in {"gtk+", "gtk"}:
            req.attrib["lib"] = "gtk"
            req.attrib["version"] = "4.0"

    stock_images = collect_stock_images(root)

    for obj in list(root.findall("object")):
        convert_object(root, obj, stock_images)

    # Remove top-level GtkImage objects that were only referenced via button "image" property
    referenced_ids: set[str] = set()
    for p in root.findall(".//property"):
        if p.text:
            referenced_ids.add(p.text.strip())
    for obj in list(root.findall("object")):
        if obj.attrib.get("class") == "GtkImage":
            oid = obj.attrib.get("id", "")
            if oid and oid not in referenced_ids:
                root.remove(obj)

    dst_path.parent.mkdir(parents=True, exist_ok=True)
    ET.indent(tree, space="  ")
    tree.write(dst_path, encoding="utf-8", xml_declaration=True)


def convert_gresource(gresource_xml: Path, src_root: Path, out_dir: Path, out_xml: Path) -> int:
    tree = ET.parse(gresource_xml)
    root = tree.getroot()
    converted = 0

    for file_el in root.findall(".//file"):
        rel = (file_el.text or "").strip()
        if rel.endswith(".ui"):
            src_ui = src_root / rel
            dst_ui = out_dir / rel
            convert_ui_file(src_ui, dst_ui)
            converted += 1

    out_xml.parent.mkdir(parents=True, exist_ok=True)
    tree.write(out_xml, encoding="utf-8", xml_declaration=True)
    return converted


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Convert GtkBuilder .ui files from GTK 3 to GTK 4.")
    parser.add_argument("--gresource", type=Path, help="Path to GTK 3 resources.xml")
    parser.add_argument("--src-root", type=Path, help="Source root directory for resources.xml entries")
    parser.add_argument("--out-dir", type=Path, help="Output directory for converted .ui files")
    parser.add_argument("--out-xml", type=Path, help="Output GTK 4 resources.xml path")
    parser.add_argument("input_ui", nargs="?", type=Path, help="Single input .ui file")
    parser.add_argument("output_ui", nargs="?", type=Path, help="Single output .ui file")
    args = parser.parse_args(argv)

    if args.gresource:
        if not (args.src_root and args.out_dir and args.out_xml):
            parser.error("--gresource requires --src-root, --out-dir, and --out-xml")
        count = convert_gresource(args.gresource, args.src_root, args.out_dir, args.out_xml)
        print(f"Converted {count} GtkBuilder .ui files to GTK 4 in {args.out_dir}")
        return 0

    if args.input_ui and args.output_ui:
        convert_ui_file(args.input_ui, args.output_ui)
        return 0

    parser.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
