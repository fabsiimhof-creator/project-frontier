# -*- coding: utf-8 -*-
"""Laeuft automatisch beim Oeffnen des Projekts im Unreal Editor.

Importiert einmalig alle Texturen, Icons und Sounds aus SourceAssets/ und baut daraus die
Materialien unter /Game/Frontier. Neu ausloesen: Ordner Content/Frontier loeschen und den
Editor neu starten, oder in der Python-Konsole:  import frontier_import; frontier_import.run()
"""
import unreal
import frontier_import

_handle = None


def _tick(_delta):
    global _handle
    if unreal.AssetRegistryHelpers.get_asset_registry().is_loading_assets():
        return
    unreal.unregister_slate_post_tick_callback(_handle)
    if frontier_import.is_needed():
        frontier_import.run()


_handle = unreal.register_slate_post_tick_callback(_tick)
