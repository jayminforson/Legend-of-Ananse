# Pending cultural review: Adinkra symbols and sacred references

Jaymin asked for real Adinkra symbols in the art. The PRD and the Environment Build Spec both say any named Adinkra
symbol or sacred object needs the cultural reviewer's sign-off. Everything below is **in the game now but pending review**.
Each one can be swapped or removed by editing one line in `Tools/art/scripts` and re-running the build.

The symbols are drawn in `scripts/adinkra.py`. The reference sheet is `renders/adinkra_reference_sheet.png`.

| Symbol | Meaning we intended | Where it appears | Asset / texture | Defined in |
|---|---|---|---|---|
| Ananse Ntontan (spider's web) | Wisdom, creativity, the complexity of life; Ananse's own sign | Stamped on Ananse's cloth | `M_Ananse_Cloth`, `T_Ananse_Cloth_D` on `SKM_Ananse` | `build_ananse.py` |
| Sankofa (heart form) | "Go back and get it": Ananse returning for Ntikuma | Ananse's cloth; raised relief on village walls | `T_Ananse_Cloth_D`; `SM_SHR_Wall_2m/4m_Relief`, `SM_SHR_ReliefPanel_1x1_Sankofa` | `build_ananse.py`, `build_env.py` |
| Nkyinkyim (twisting) | Initiative, dynamism, versatility: the trickster's path | Ananse's cloth | `T_Ananse_Cloth_D` | `build_ananse.py` |
| Owuo Atwedee (ladder of death) | Mortality: everyone climbs it. Funeral context | Grave-Keeper sash, Herald's red cloth strips, hunter wraiths' cloth, funeral canopy and bier cloth | `T_GraveKeeper_Sash_D`, `T_Herald_ClothRed_D`, `T_Hunter_Cloth_D`, `T_SHR_FuneralCloth_D` (`SM_VIL_FuneralCanopy_6m`, `SM_VIL_FuneralBier`, `SM_VIL_DryingRack`, `SM_VIL_Loom`) | `build_cast.py`, `build_env.py` |
| Adinkrahene (chief of Adinkra) | Greatness, leadership | Herald's black cloth strips, hunter wraiths' cloth, hungry ghosts' cloth, funeral canopy, wall reliefs | `T_Herald_ClothBlack_D`, `T_Hunter_Cloth_D`, `T_Ghost_Cloth_D`, `T_SHR_FuneralCloth_D`, `SM_SHR_ReliefPanel_1x1_Adinkrahene`, relief walls | `build_cast.py`, `build_env.py` |
| Akoma (the heart) | Patience, tolerance | Hungry ghosts' faded cloth | `T_Ghost_Cloth_D` | `build_cast.py` |
| Fihankra (compound house) | Security and safety of the home | Raised relief on village walls | `SM_SHR_Wall_2m/4m_Relief`, `SM_SHR_ReliefPanel_1x1_Fihankra` | `build_env.py` |
| Dwennimmen (ram's horns) | Humility together with strength | Raised relief on village walls | `SM_SHR_Wall_2m/4m_Relief`, `SM_SHR_ReliefPanel_1x1_Dwennimmen` | `build_env.py` |

## Questions for the reviewer

- Are the drawn shapes accurate enough, especially Ananse Ntontan and Nkyinkyim, which are simplified?
- Is it right to put Adinkrahene on Owuo's servants (the Herald, the hunters)? It was chosen for "greatness" in a
  funeral setting, but it may read as honouring them.
- Is Owuo Atwedee on everyday funeral cloth (canopy, bier) appropriate, or should it be kept for Owuo's side only?
- Other sacred references in the cast that also need a check: the Grave-Keeper's clay pot over the head, the Herald's
  funeral drum chest and talking-drum props, and the side-blown horn idea (not built yet).

## HUD and menus (Week 4, pending review)

The UI art is drawn by `scripts/build_ui.py` from the same `adinkra.py` shapes. Nothing is copied from the
AI reference mockups in `Docs/art-direction/`.

| Symbol | Meaning we intended | Where it appears | Texture |
|---|---|---|---|
| Ananse Ntontan (spider's web) | Wisdom and creativity; Ananse's own sign. It is also the name of the save (the web holds the tale) | Medallion on the Sunsum (Health) bar and the boss bar; the menu divider ornament | `T_UI_SunsumFrame`, `T_UI_Divider` |
| Sankofa (heart form) | "Go back and get it": spirit and returning for what was lost | Relief on the Sunsum bar's end caps; the glyph in the Honhom (spirit) orb | `T_UI_SunsumFrame`, `T_UI_OrbHonhom` |
| Dwennimmen (ram's horns) | Humility together with strength: a calm, composed mind | The glyph in the Adwene (mind) orb | `T_UI_OrbAdwene` |

Also for the reviewer: the HUD names use Twi words. **Sunsum** (spirit, used here for Ananse's Health),
**Adwene** (mind: the Slip-readiness orb) and **Honhom** (breath or spirit: the Wake orb) come from Jaymin's
art direction. Please check the meanings and spellings, and that they suit what each gauge shows. The
reference sheet showed a Gye Nyame-style glyph on the medallion. We used Ananse Ntontan instead, because Gye Nyame
is a sacred symbol of God's supremacy and we didn't want to put it on a health bar without the reviewer's say.
