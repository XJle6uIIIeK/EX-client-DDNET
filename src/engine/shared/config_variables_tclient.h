// This file can be included several times.

#ifndef MACRO_CONFIG_INT
#error "The config macros must be defined"
#define MACRO_CONFIG_INT(Tcme, ScriptName, Def, Min, Max, Save, Desc) ;
#define MACRO_CONFIG_COL(Tcme, ScriptName, Def, Save, Desc) ;
#define MACRO_CONFIG_STR(Tcme, ScriptName, Len, Def, Save, Desc) ;
#endif

#if defined(CONF_FAMILY_WINDOWS)
MACRO_CONFIG_INT(ExAllowAnyRes, ex_allow_any_res, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Allow arbitrary game resolution when scaling (may cause issues on Windows)")
#else
MACRO_CONFIG_INT(ExAllowAnyRes, ex_allow_any_res, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Allow arbitrary game resolution when scaling (may cause issues on Windows)")
#endif

MACRO_CONFIG_INT(ExShowChatClient, ex_show_chat_client, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show client-generated chat messages, e.g., echo")

MACRO_CONFIG_INT(ExShowFrozenText, ex_frozen_tees_text, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show number of frozen Tees in team (0=Off, 1=Show active Tee, 2=Show frozen Tee)")
MACRO_CONFIG_INT(ExShowFrozenHud, ex_frozen_tees_hud, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show frozen Tee HUD")
MACRO_CONFIG_INT(ExShowFrozenHudSkins, ex_frozen_tees_hud_skins, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use ninja or dark skin in frozen Tee HUD")

MACRO_CONFIG_INT(ExFrozenHudTeeSize, ex_frozen_tees_size, 15, 8, 20, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tee icon size in frozen Tee HUD (default 15)")
MACRO_CONFIG_INT(ExFrozenMaxRows, ex_frozen_tees_max_rows, 1, 1, 6, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Max rows in frozen Tee HUD")
MACRO_CONFIG_INT(ExFrozenHudTeamOnly, ex_frozen_tees_only_inteam, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show frozen Tee HUD only in team")

MACRO_CONFIG_INT(ExNameplatePingCircle, ex_nameplate_ping_circle, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show ping ring on name plate")
MACRO_CONFIG_INT(ExNameplateCountry, ex_nameplate_country, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show flag on name plate")
MACRO_CONFIG_INT(ExNameplateSkins, ex_nameplate_skins, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show skin name on name plate to find missing skins")

MACRO_CONFIG_INT(ExFakeCtfFlags, ex_fake_ctf_flags, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show dummy CTF flags on players (0=Off, 1=Red flag, 2=Blue flag)")

MACRO_CONFIG_INT(ExLimitMouseToScreen, ex_limit_mouse_to_screen, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Clamp mouse to screen")
MACRO_CONFIG_INT(ExScaleMouseDistance, ex_scale_mouse_distance, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Scale max mouse distance to 1000 for better aim")

MACRO_CONFIG_INT(ExHammerRotatesWithCursor, ex_hammer_rotates_with_cursor, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Rotate hammer with cursor like other weapons")

MACRO_CONFIG_INT(ExMiniVoteHud, ex_mini_vote_hud, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Mini voting UI")

// Anti Latency Tools
MACRO_CONFIG_INT(ExRemoveAnti, ex_remove_anti, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "While your tee is frozen, gradually shorten prediction up to the configured limit so displayed movement stays closer to server updates.")
MACRO_CONFIG_INT(ExUnfreezeLagTicks, ex_remove_anti_ticks, 5, 0, 20, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Max prediction ticks reduced")
MACRO_CONFIG_INT(ExUnfreezeLagDelayTicks, ex_remove_anti_delay_ticks, 25, 5, 150, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ticks after freeze before applying max prediction reduction")

MACRO_CONFIG_INT(ExUnpredOthersInFreeze, ex_unpred_others_in_freeze, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Do not predict other players when frozen")
MACRO_CONFIG_INT(ExPredMarginInFreeze, ex_pred_margin_in_freeze, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable custom prediction margin when frozen")
MACRO_CONFIG_INT(ExPredMarginInFreezeAmount, ex_pred_margin_in_freeze_amount, 15, 0, 2000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Prediction margin when frozen")

MACRO_CONFIG_INT(ExShowOthersGhosts, ex_show_others_ghosts, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Draw a ghost at the server position of other tees so you can compare it with their predicted position.")
MACRO_CONFIG_INT(ExSwapGhosts, ex_swap_ghosts, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "When other players' ghosts are visible, draw the solid tee at the server position and the ghost at the predicted position.")
MACRO_CONFIG_INT(ExHideFrozenGhosts, ex_hide_frozen_ghosts, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Hide other players' ghosts when frozen")

MACRO_CONFIG_INT(ExPredGhostsAlpha, ex_pred_ghosts_alpha, 100, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Prediction ghost opacity (0-100)")
MACRO_CONFIG_INT(ExUnpredGhostsAlpha, ex_unpred_ghosts_alpha, 50, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Unpredictable ghost opacity (0-100)")
MACRO_CONFIG_INT(ExRenderGhostAsCircle, ex_render_ghost_as_circle, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Render ghosts as circles instead of Tee")

MACRO_CONFIG_INT(ExShowCenter, ex_show_center, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Draw lines showing screen/clickbox center")
MACRO_CONFIG_INT(ExShowCenterWidth, ex_show_center_width, 0, 0, 20, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Center line width (requires ex_show_center)")
MACRO_CONFIG_COL(ExShowCenterColor, ex_show_center_color, 1694498688, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Center line color (requires ex_show_center)") // transparent red

MACRO_CONFIG_INT(ExInputDebounce, ex_input_debounce, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Preserve button presses shorter than one simulation tick")
MACRO_CONFIG_INT(ExInputs, ex_inputs, 1, 1, 10, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Input prediction mode (1 = fast, 2 = best, 3 = saiko, 4 = delta, 5 = f, 6 = cloud, 7 = meow, 8 = snow, 9 = next, 10 = extended)")
MACRO_CONFIG_INT(ExBestInputAmount, ex_best_input_amount, 0, 0, 1000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Best input prediction amount in 0.01 ticks")
MACRO_CONFIG_INT(ExBestInputSmoothing, ex_best_input_smoothing, 0, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Best input smoothing amount (0-100%)")
MACRO_CONFIG_INT(ExBestInputLatencyComp, ex_best_input_latency_comp, 0, 0, 50, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Best input latency compensation (0-50%)")
MACRO_CONFIG_INT(ExBestInputInterpolation, ex_best_input_interpolation, 1, 1, 3, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Best input interpolation mode (1 = linear, 2 = cubic, 3 = smooth)")
MACRO_CONFIG_INT(ExBestInputOthers, ex_best_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply best input to other tees")
MACRO_CONFIG_INT(ExSaikoInputAmount, ex_saiko_input_amount, 0, 0, 500, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Saiko input amount in 0.01 ticks")
MACRO_CONFIG_INT(ExSaikoInputOthers, ex_saiko_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply Saiko input to other tees")
MACRO_CONFIG_INT(ExDeltaInputAmount, ex_delta_input_amount, 0, 0, 500, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Delta input amount in 0.01 ticks")
MACRO_CONFIG_INT(ExDeltaInputOthers, ex_delta_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply delta input to other tees")
MACRO_CONFIG_INT(ExFInputAmount, ex_f_input_amount, 0, 0, 5000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "F input amount in 0.001-tick units (0=off, 1000=1.000 ticks, max 5000=5.000 ticks)")
MACRO_CONFIG_INT(ExFInputOthers, ex_f_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply F input to other tees")
MACRO_CONFIG_INT(ExCloudInputAmount, ex_cloud_input_amount, 0, 0, 500, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cloud input amount in 0.01 ticks")
MACRO_CONFIG_INT(ExCloudInputOthers, ex_cloud_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply cloud input to other tees")
MACRO_CONFIG_INT(ExMeowInputAmount, ex_meow_input_amount, 0, 0, 5000000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Meow input amount in millionths of a tick")
MACRO_CONFIG_INT(ExMeowInputOthers, ex_meow_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply Meow input to other tees")
MACRO_CONFIG_INT(ExSnowInputAmount, ex_snow_input_amount, 0, 0, 500, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Snow input amount in 0.01 ticks")
MACRO_CONFIG_INT(ExSnowInputHookAmountEnabled, ex_snow_input_hook_amount_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Set a separate Snow input amount for hooks")
MACRO_CONFIG_INT(ExSnowInputHookAmount, ex_snow_input_hook_amount, 37, 1, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Snow input hook amount in milliseconds")
MACRO_CONFIG_INT(ExSnowInputOthers, ex_snow_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply Snow input to other tees")
MACRO_CONFIG_INT(ExNextInputAmount, ex_next_input_amount, 0, 0, 500, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Next input amount in 0.01 ticks")
MACRO_CONFIG_INT(ExNextInputOthers, ex_next_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply Next input to other tees")
MACRO_CONFIG_INT(ExSnapTap, ex_snap_tap, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable Snap Tap for opposite left/right inputs")
MACRO_CONFIG_INT(ExSnapTapDelay, ex_snap_tap_delay, 0, 0, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Snap Tap direction switch delay in milliseconds (0 = off)")
MACRO_CONFIG_INT(ExMotionBlur, ex_motion_blur, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable motion blur via previous-frame blending")
MACRO_CONFIG_INT(ExMotionBlurStrength, ex_motion_blur_strength, 50, 0, 95, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Strength of motion blur frame blending (0-95%)")
MACRO_CONFIG_INT(ExDetectBest, ex_detect_best, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Get BestClient presence from its public server list")
MACRO_CONFIG_INT(ExDetectRush, ex_detect_rush, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Detect RushieClient skin markers")
MACRO_CONFIG_INT(ExClientBadges, ex_client_badges, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show client badges in nameplates")
MACRO_CONFIG_INT(ExScoreBadges, ex_score_badges, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show client badges in scoreboard")
MACRO_CONFIG_INT(ExFastInput, ex_fast_input, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use your latest input in local prediction before the next tick so movement appears sooner.")
MACRO_CONFIG_INT(ExFastInputAmount, ex_fast_input_amount, 20, 1, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Milliseconds to apply quick input early")
MACRO_CONFIG_INT(ExFastInputOthers, ex_fast_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply quick input to other Tees as well")

MACRO_CONFIG_INT(ExAntiPingImproved, ex_antiping_improved, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use alternative antiping smoothing, incompatible with cl_antiping_smooth")
MACRO_CONFIG_INT(ExAntiPingNegativeBuffer, ex_antiping_negative_buffer, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "With improved smoothing, erratic movement keeps other tees near their server positions for longer. This can help in Gores but makes network jitter more visible.")
MACRO_CONFIG_INT(ExAntiPingStableDirection, ex_antiping_stable_direction, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "More optimistic prediction along Tee's stable direction, reduces delay to stabilize")
MACRO_CONFIG_INT(ExAntiPingUncertaintyScale, ex_antiping_uncertainty_scale, 150, 25, 400, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Scale uncertainty duration by ping (100=1.0x)")

MACRO_CONFIG_INT(ExColorFreeze, ex_color_freeze, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use skin color when Tee is frozen")
MACRO_CONFIG_INT(ExColorFreezeDarken, ex_color_freeze_darken, 90, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Darken Tee color when frozen (0-100)")
MACRO_CONFIG_INT(ExColorFreezeFeet, ex_color_freeze_feet, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use skin color for frozen Tee's feet")

// Revert Variables
MACRO_CONFIG_INT(ExSmoothPredictionMargin, ex_prediction_margin_smooth, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Smooth prediction margin (weakens ping jitter correction, restores old behavior)")
MACRO_CONFIG_INT(ExFreezeKatana, ex_frozen_katana, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show katana on frozen players (restores old behavior)")
MACRO_CONFIG_INT(ExOldTeamColors, ex_old_team_colors, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use old rainbow team colors (restores old behavior)")
MACRO_CONFIG_INT(ExRevertHookLine, ex_revert_hook_line, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Restore old single-segment hook collision line behavior")

// 落水自动表情
MACRO_CONFIG_INT(ExFreezeChatEnabled, ex_freeze_chat_enabled, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Send emote when entering freeze")
MACRO_CONFIG_INT(ExFreezeChatEmoticon, ex_freeze_chat_emoticon, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Send emote when entering freeze")
MACRO_CONFIG_INT(ExFreezeChatEmoticonId, ex_freeze_chat_emoticon_id, 7, 0, 15, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Emote ID to send when entering freeze (0-15)")

// Outline Variables
MACRO_CONFIG_INT(ExEntitiesRounding, ex_entities_rounding, 0, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Entity contour rounding in percent (0 = square, 100 = circle)")
MACRO_CONFIG_INT(ExEntitiesRoundingMode, ex_entities_rounding_mode, 2, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Entity rounding corners (0 = outer, 1 = inner, 2 = both)")
MACRO_CONFIG_INT(ExOutline, ex_outline, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable tile outlines")
MACRO_CONFIG_INT(ExOutlineEntities, ex_outline_in_entities, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show outlines only on entity layer")

MACRO_CONFIG_INT(ExOutlineSolid, ex_outline_solid, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show hookable tile outlines")
MACRO_CONFIG_INT(ExOutlineNoHook, ex_outline_nohook, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show unhookable tile outlines")
MACRO_CONFIG_INT(ExOutlineDeepFreeze, ex_outline_deep_freeze, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show deep freeze tile outlines")
MACRO_CONFIG_INT(ExOutlineDeepUnfreeze, ex_outline_deep_unfreeze, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show deep unfreeze tile outlines")
MACRO_CONFIG_INT(ExOutlineFreeze, ex_outline_freeze, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show freeze tile outlines")
MACRO_CONFIG_INT(ExOutlineUnfreeze, ex_outline_unfreeze, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show unfreeze tile outlines")
MACRO_CONFIG_INT(ExOutlineKill, ex_outline_kill, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show death tile outlines")
MACRO_CONFIG_INT(ExOutlineTele, ex_outline_tele, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show teleporter tile outlines")

MACRO_CONFIG_INT(ExOutlineWidthSolid, ex_outline_width_solid, 2, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Hookable tile outline width")
MACRO_CONFIG_INT(ExOutlineWidthNoHook, ex_outline_width_nohook, 2, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Unhookable tile outline width")
MACRO_CONFIG_INT(ExOutlineWidthDeepFreeze, ex_outline_width_deep_freeze, 2, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Deep freeze tile outline width")
MACRO_CONFIG_INT(ExOutlineWidthDeepUnfreeze, ex_outline_width_deep_unfreeze, 2, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Deep unfreeze tile outline width")
MACRO_CONFIG_INT(ExOutlineWidthFreeze, ex_outline_width_freeze, 2, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Freeze tile outline width")
MACRO_CONFIG_INT(ExOutlineWidthUnfreeze, ex_outline_width_unfreeze, 2, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Unfreeze tile outline width")
MACRO_CONFIG_INT(ExOutlineWidthKill, ex_outline_width_kill, 2, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Death tile outline width")
MACRO_CONFIG_INT(ExOutlineWidthTele, ex_outline_width_tele, 2, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Teleport tile outline width")

// Migrate legacy 24-bit colors once so a saved zero alpha stays transparent.
MACRO_CONFIG_INT(ExOutlineAlphaMigrated, ex_outline_alpha_migrated, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Outline color alpha migration")
MACRO_CONFIG_COL(ExOutlineColorSolid, ex_outline_color_solid, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Hookable tile outline color") // #FF0000
MACRO_CONFIG_COL(ExOutlineColorNoHook, ex_outline_color_nohook, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Unhookable tile outline color") // #FF0000
MACRO_CONFIG_COL(ExOutlineColorFreeze, ex_outline_color_freeze, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Freeze tile outline color") // #FF0000
MACRO_CONFIG_COL(ExOutlineColorDeepFreeze, ex_outline_color_deep_freeze, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Deep freeze tile outline color") // #FF0000
MACRO_CONFIG_COL(ExOutlineColorUnfreeze, ex_outline_color_unfreeze, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Unfreeze tile outline color") // #FF0000
MACRO_CONFIG_COL(ExOutlineColorDeepUnfreeze, ex_outline_color_deep_unfreeze, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Deep unfreeze tile outline color") // #FF0000
MACRO_CONFIG_COL(ExOutlineColorKill, ex_outline_color_kill, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Death tile outline color") // #FF0000
MACRO_CONFIG_COL(ExOutlineColorTele, ex_outline_color_tele, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Teleport tile outline color") // #FF0000

// 色标等距分布；现有颜色配置始终是第一个色标。
MACRO_CONFIG_INT(ExOutlineColorCountSolid, ex_outline_color_count_solid, 1, 1, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Outline color count")
MACRO_CONFIG_COL(ExOutlineColorSolid2, ex_outline_color_solid_2, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Hookable tile outline color")
MACRO_CONFIG_COL(ExOutlineColorSolid3, ex_outline_color_solid_3, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Hookable tile outline color")
MACRO_CONFIG_COL(ExOutlineColorSolid4, ex_outline_color_solid_4, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Hookable tile outline color")
MACRO_CONFIG_COL(ExOutlineColorSolid5, ex_outline_color_solid_5, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Hookable tile outline color")
MACRO_CONFIG_INT(ExOutlineColorCountNoHook, ex_outline_color_count_nohook, 1, 1, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Outline color count")
MACRO_CONFIG_COL(ExOutlineColorNoHook2, ex_outline_color_nohook_2, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Unhookable tile outline color")
MACRO_CONFIG_COL(ExOutlineColorNoHook3, ex_outline_color_nohook_3, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Unhookable tile outline color")
MACRO_CONFIG_COL(ExOutlineColorNoHook4, ex_outline_color_nohook_4, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Unhookable tile outline color")
MACRO_CONFIG_COL(ExOutlineColorNoHook5, ex_outline_color_nohook_5, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Unhookable tile outline color")
MACRO_CONFIG_INT(ExOutlineColorCountFreeze, ex_outline_color_count_freeze, 1, 1, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Outline color count")
MACRO_CONFIG_COL(ExOutlineColorFreeze2, ex_outline_color_freeze_2, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Freeze tile outline color")
MACRO_CONFIG_COL(ExOutlineColorFreeze3, ex_outline_color_freeze_3, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Freeze tile outline color")
MACRO_CONFIG_COL(ExOutlineColorFreeze4, ex_outline_color_freeze_4, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Freeze tile outline color")
MACRO_CONFIG_COL(ExOutlineColorFreeze5, ex_outline_color_freeze_5, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Freeze tile outline color")
MACRO_CONFIG_INT(ExOutlineColorCountDeepFreeze, ex_outline_color_count_deep_freeze, 1, 1, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Outline color count")
MACRO_CONFIG_COL(ExOutlineColorDeepFreeze2, ex_outline_color_deep_freeze_2, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Deep freeze tile outline color")
MACRO_CONFIG_COL(ExOutlineColorDeepFreeze3, ex_outline_color_deep_freeze_3, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Deep freeze tile outline color")
MACRO_CONFIG_COL(ExOutlineColorDeepFreeze4, ex_outline_color_deep_freeze_4, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Deep freeze tile outline color")
MACRO_CONFIG_COL(ExOutlineColorDeepFreeze5, ex_outline_color_deep_freeze_5, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Deep freeze tile outline color")
MACRO_CONFIG_INT(ExOutlineColorCountUnfreeze, ex_outline_color_count_unfreeze, 1, 1, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Outline color count")
MACRO_CONFIG_COL(ExOutlineColorUnfreeze2, ex_outline_color_unfreeze_2, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Unfreeze tile outline color")
MACRO_CONFIG_COL(ExOutlineColorUnfreeze3, ex_outline_color_unfreeze_3, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Unfreeze tile outline color")
MACRO_CONFIG_COL(ExOutlineColorUnfreeze4, ex_outline_color_unfreeze_4, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Unfreeze tile outline color")
MACRO_CONFIG_COL(ExOutlineColorUnfreeze5, ex_outline_color_unfreeze_5, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Unfreeze tile outline color")
MACRO_CONFIG_INT(ExOutlineColorCountDeepUnfreeze, ex_outline_color_count_deep_unfreeze, 1, 1, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Outline color count")
MACRO_CONFIG_COL(ExOutlineColorDeepUnfreeze2, ex_outline_color_deep_unfreeze_2, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Deep unfreeze tile outline color")
MACRO_CONFIG_COL(ExOutlineColorDeepUnfreeze3, ex_outline_color_deep_unfreeze_3, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Deep unfreeze tile outline color")
MACRO_CONFIG_COL(ExOutlineColorDeepUnfreeze4, ex_outline_color_deep_unfreeze_4, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Deep unfreeze tile outline color")
MACRO_CONFIG_COL(ExOutlineColorDeepUnfreeze5, ex_outline_color_deep_unfreeze_5, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Deep unfreeze tile outline color")
MACRO_CONFIG_INT(ExOutlineColorCountKill, ex_outline_color_count_kill, 1, 1, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Outline color count")
MACRO_CONFIG_COL(ExOutlineColorKill2, ex_outline_color_kill_2, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Death tile outline color")
MACRO_CONFIG_COL(ExOutlineColorKill3, ex_outline_color_kill_3, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Death tile outline color")
MACRO_CONFIG_COL(ExOutlineColorKill4, ex_outline_color_kill_4, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Death tile outline color")
MACRO_CONFIG_COL(ExOutlineColorKill5, ex_outline_color_kill_5, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Death tile outline color")
MACRO_CONFIG_INT(ExOutlineColorCountTele, ex_outline_color_count_tele, 1, 1, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Outline color count")
MACRO_CONFIG_COL(ExOutlineColorTele2, ex_outline_color_tele_2, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Teleport tile outline color")
MACRO_CONFIG_COL(ExOutlineColorTele3, ex_outline_color_tele_3, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Teleport tile outline color")
MACRO_CONFIG_COL(ExOutlineColorTele4, ex_outline_color_tele_4, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Teleport tile outline color")
MACRO_CONFIG_COL(ExOutlineColorTele5, ex_outline_color_tele_5, 0xFFFF0000u, CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_COLALPHA, "Teleport tile outline color")

// Indicator Variables
MACRO_CONFIG_COL(ExIndicatorAlive, ex_indicator_alive, 255, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Player indicator alive Tee color")
MACRO_CONFIG_COL(ExIndicatorFreeze, ex_indicator_freeze, 65407, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Player indicator frozen Tee color")
MACRO_CONFIG_COL(ExIndicatorSaved, ex_indicator_dead, 0, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Player indicator unfreezing Tee color")
MACRO_CONFIG_INT(ExIndicatorOffset, ex_indicator_offset, 42, 16, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Indicator offset distance")
MACRO_CONFIG_INT(ExIndicatorOffsetMax, ex_indicator_offset_max, 100, 16, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Max offset distance for variable offset")
MACRO_CONFIG_INT(ExIndicatorVariableDistance, ex_indicator_variable_distance, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Indicator moves farther away as distance increases")
MACRO_CONFIG_INT(ExIndicatorMaxDistance, ex_indicator_variable_max_distance, 1000, 500, 7000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Max distance for variable offset calculation")
MACRO_CONFIG_INT(ExIndicatorRadius, ex_indicator_radius, 4, 1, 16, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Indicator radius")
MACRO_CONFIG_INT(ExIndicatorOpacity, ex_indicator_opacity, 50, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Indicator transparency")
MACRO_CONFIG_INT(ExPlayerIndicator, ex_player_indicator, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show radial indicators of other Tees")
MACRO_CONFIG_INT(ExPlayerIndicatorFreeze, ex_player_indicator_freeze, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show only frozen Tees in indicators")
MACRO_CONFIG_INT(ExIndicatorTeamOnly, ex_indicator_inteam, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show indicators only within team")
MACRO_CONFIG_INT(ExIndicatorTees, ex_indicator_tees, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use Tee icons instead of circles")
MACRO_CONFIG_INT(ExIndicatorHideVisible, ex_indicator_hide_visible_tees, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Do not show Tees visible on screen")

// Bind Wheel
MACRO_CONFIG_INT(ExResetBindWheelMouse, ex_reset_bindwheel_mouse, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Reset mouse position when opening bind wheel")
MACRO_CONFIG_INT(ExBindWheelLayout, ex_bindwheel_layout, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Bind menu layout: 0 = radial wheel, 1 = rounded panel")

// Regex chat matching
MACRO_CONFIG_STR(ExRegexChatIgnore, ex_regex_chat_ignore, 512, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Filter chat messages by regular expression")

// Misc visual
MACRO_CONFIG_INT(ExWhiteFeet, ex_white_feet, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Render all feet as solid white base")
MACRO_CONFIG_INT(ExMovingTilesEntities, ex_moving_tiles_entities, 1, 0, 3, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Moving tiles in entities (0 off, 1 map, 2 assets, 3 combined)")
MACRO_CONFIG_INT(ExPredictMovingTiles, ex_predict_moving_tiles, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Predict moving freeze, unfreeze and stopper zones on compatible maps")

MACRO_CONFIG_INT(ExMiniDebug, ex_mini_debug, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show your coordinates and aim angle on the HUD, or those of the tee you are watching. Free view shows coordinates only.")

MACRO_CONFIG_INT(ExShowhudDummyPosition, ex_showhud_dummy_position, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show dummy position in movement info HUD")
MACRO_CONFIG_INT(ExShowhudDummySpeed, ex_showhud_dummy_speed, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show dummy velocity in movement info HUD")
MACRO_CONFIG_INT(ExShowhudDummyAngle, ex_showhud_dummy_angle, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show dummy angle in movement info HUD")
MACRO_CONFIG_INT(ExShowLocalTimeSeconds, ex_show_local_time_seconds, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Include seconds in local time display")

MACRO_CONFIG_INT(ExNotifyWhenLast, ex_last_notify, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Notify me when I'm the last unfrozen player")
MACRO_CONFIG_COL(ExNotifyWhenLastColor, ex_last_notify_color, 0x19FF80, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Last unfrozen player alert color")
MACRO_CONFIG_STR(ExNotifyWhenLastText, ex_last_notify_text, 64, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Alive notification text")

MACRO_CONFIG_INT(ExRenderCursorSpec, ex_cursor_in_spec, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Render crosshair in free spectate mode")
MACRO_CONFIG_INT(ExRenderCursorSpecAlpha, ex_cursor_in_spec_alpha, 100, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Crosshair opacity in free spectate")

// MACRO_CONFIG_INT(ExRenderNameplateSpec, ex_render_nameplate_spec, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "旁观时渲染名字板")

MACRO_CONFIG_INT(ExTinyTees, ex_tiny_tees, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Scale down Tee")
MACRO_CONFIG_INT(ExTinyTeeSize, ex_indicator_tees_size, 100, 85, 115, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Small Tee size")
MACRO_CONFIG_INT(ExTinyTeesOthers, ex_tiny_tees_others, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Scale down other Tees as well")

MACRO_CONFIG_INT(ExCursorScale, ex_cursor_scale, 100, 0, 500, CFGFLAG_CLIENT | CFGFLAG_SAVE, "In-game crosshair scale percent (50=half, 200=double)")
MACRO_CONFIG_INT(ExCursorRotation, ex_cursor_rotation, 0, -720, 720, CFGFLAG_CLIENT | CFGFLAG_SAVE, "In-game crosshair rotation speed in degrees per second (0=static, negative=reverse)")

// Rainbow
MACRO_CONFIG_INT(ExRainbowTees, ex_rainbow_tees, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable rainbow rendering for Tee")
MACRO_CONFIG_INT(ExRainbowHook, ex_rainbow_hook, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable rainbow rendering for hook")
MACRO_CONFIG_INT(ExRainbowWeapon, ex_rainbow_weapon, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable rainbow rendering for weapon")

MACRO_CONFIG_INT(ExRainbowOthers, ex_rainbow_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable rainbow rendering for other players' Tees")
MACRO_CONFIG_INT(ExRainbowMode, ex_rainbow_mode, 1, 1, 4, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Rainbow mode (1=Rainbow, 2=Pulse, 3=Dark, 4=Random)")
MACRO_CONFIG_INT(ExRainbowSpeed, ex_rainbow_speed, 100, 0, 10000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Rainbow speed percent (50=half speed, 200=double)")

// War List
MACRO_CONFIG_INT(ExWarList, ex_warlist, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable visual markers for enemy list")
MACRO_CONFIG_INT(ExWarListShowClan, ex_warlist_show_clan_if_war, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show clan on nameplates for enemies")
MACRO_CONFIG_INT(ExWarListReason, ex_warlist_reason, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show enemy reason")
MACRO_CONFIG_INT(ExWarListChat, ex_warlist_chat, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show enemy color in chat")
MACRO_CONFIG_INT(ExWarListScoreboard, ex_warlist_scoreboard, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show enemy color in scoreboard")
MACRO_CONFIG_INT(ExWarListAllowDuplicates, ex_warlist_allow_duplicates, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Allow duplicate enemy entries")
MACRO_CONFIG_INT(ExWarListSpectate, ex_warlist_spectate, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show enemy color in spectator menu")

MACRO_CONFIG_INT(ExWarListIndicator, ex_warlist_indicator, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use enemy list to drive player indicators")
MACRO_CONFIG_INT(ExWarListIndicatorColors, ex_warlist_indicator_colors, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use enemy color instead of frozen color")
MACRO_CONFIG_INT(ExWarListIndicatorAll, ex_warlist_indicator_all, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show all enemy groups")
MACRO_CONFIG_INT(ExWarListIndicatorEnemy, ex_warlist_indicator_enemy, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show enemy group players")
MACRO_CONFIG_INT(ExWarListIndicatorTeam, ex_warlist_indicator_team, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show team group players")

// Trails
MACRO_CONFIG_INT(ExTeeTrail, ex_tee_trail, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable Tee trail")
MACRO_CONFIG_INT(ExTeeTrailOthers, ex_tee_trail_others, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show Tee trail for others")
MACRO_CONFIG_INT(ExTeeTrailWidth, ex_tee_trail_width, 15, 0, 20, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Trail width")
MACRO_CONFIG_INT(ExTeeTrailLength, ex_tee_trail_length, 25, 5, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Trail length")
MACRO_CONFIG_INT(ExTeeTrailAlpha, ex_tee_trail_alpha, 80, 1, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Trail opacity")
MACRO_CONFIG_COL(ExTeeTrailColor, ex_tee_trail_color, 255, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Trail color")
MACRO_CONFIG_INT(ExTeeTrailTaper, ex_tee_trail_taper, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Taper trail ends")
MACRO_CONFIG_INT(ExTeeTrailFade, ex_tee_trail_fade, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Fade opacity along trail length")
MACRO_CONFIG_INT(ExTeeTrailColorMode, ex_tee_trail_color_mode, 1, 1, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tee trail color mode (1=Solid, 2=Current Tee color, 3=Rainbow, 4=Tee speed, 5=Random)")
// 继续接受旧配置的 4、5，实际渲染和菜单统一解析为漫画、魔法。
MACRO_CONFIG_INT(ExTeeTrailStyle, ex_tee_trail_style, 0, 0, 10, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tee trail style (0=Original, 1=Manga, 2=Magic, 3=Pixel, 4=Legacy manga, 5=Legacy magic, 6=Aurora, 7=Ink, 8=Ignis, 9=Stardust, 10=Black Flash)")
MACRO_CONFIG_INT(ExTeeTrailStyleColors, ex_tee_trail_style_colors, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use the selected tee trail style palette")

// Chat Reply
MACRO_CONFIG_INT(ExAutoReplyMuted, ex_auto_reply_muted, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Auto-reply to muted players")
MACRO_CONFIG_STR(ExAutoReplyMutedMessage, ex_auto_reply_muted_message, 128, "I have muted you", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Reply to messages from muted players")
MACRO_CONFIG_INT(ExAutoReplyMinimized, ex_auto_reply_minimized, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Auto-reply when game minimized")
MACRO_CONFIG_STR(ExAutoReplyMinimizedMessage, ex_auto_reply_minimized_message, 128, "I am not tabbed in", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Message to reply when game minimized")

// Voting
MACRO_CONFIG_INT(ExAutoVoteWhenFar, ex_auto_vote_when_far, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Auto vote on map change after min duration (0=Off, 1=Oppose, 2=Agree)")
MACRO_CONFIG_STR(ExAutoVoteWhenFarMessage, ex_auto_vote_when_far_message, 128, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Message to send on auto vote, leave empty to not send")
MACRO_CONFIG_INT(ExAutoVoteWhenFarTime, ex_auto_vote_when_far_time, 5, 0, 20, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Wait time before triggering auto vote")

// Font
MACRO_CONFIG_STR(ExCustomFont, ex_custom_font, 255, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Custom font for Latin text (family, or family + style)")
MACRO_CONFIG_INT(ExShowSystemFonts, ex_show_system_fonts, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show system fonts")
// 字重有效范围按所选可变字体的 wght 轴钳制（轴上限可达 1000），此处只做安全网。
MACRO_CONFIG_INT(ExCustomFontWeight, ex_custom_font_weight, 400, 1, 1000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Variable custom font weight for Latin text")
MACRO_CONFIG_STR(ExCustomFontCjk, ex_custom_font_cjk, 255, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Custom font for Chinese/CJK text (family, or family + style); empty = follow the Latin custom font")
MACRO_CONFIG_INT(ExCustomFontWeightCjk, ex_custom_font_weight_cjk, 400, 1, 1000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Variable custom font weight for Chinese/CJK text")
MACRO_CONFIG_STR(ExCustomFontIcons, ex_custom_font_icons, 255, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Custom font for icon/symbol glyphs; empty = follow CJK or Latin font")

// Bg Draw
MACRO_CONFIG_INT(ExBgDrawWidth, ex_bg_draw_width, 5, 1, 50, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Background stroke width")
MACRO_CONFIG_INT(ExBgDrawFadeTime, ex_bg_draw_fade_time, 0, 0, 600, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Stroke retention time (0=Never disappear)")
MACRO_CONFIG_INT(ExBgDrawMaxItems, ex_bg_draw_max_items, 128, 0, 2048, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Max stroke entries to keep")
MACRO_CONFIG_COL(ExBgDrawColor, ex_bg_draw_color, 14024576, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Background stroke color")
MACRO_CONFIG_INT(ExBgDrawAutoSaveLoad, ex_bg_draw_auto_save_load, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Auto save and load background strokes")

// Animations
MACRO_CONFIG_INT(ExAnimateWheelTime, ex_animate_wheel_time, 350, 0, 1000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Emote and binding wheel animation duration (ms, 0=No animation, 1000=1 sec)")

// Pets
MACRO_CONFIG_INT(ExPetShow, ex_pet_show, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show pet")
MACRO_CONFIG_STR(ExPetSkin, ex_pet_skin, 24, "twinbop", CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_INSENSITIVE, "Pet skin")
MACRO_CONFIG_INT(ExPetSize, ex_pet_size, 60, 10, 500, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Pet size relative to normal player")
MACRO_CONFIG_INT(ExPetAlpha, ex_pet_alpha, 90, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Pet opacity (100=Opaque, 50=Semi-transparent)")

// Change name near finish
MACRO_CONFIG_INT(ExChangeNameNearFinish, ex_change_name_near_finish, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Try to change name near finish")
MACRO_CONFIG_STR(ExFinishName, ex_finish_name, 16, "nameless tee", CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_INSENSITIVE, "Name to change to near finish (when ex_change_name_near_finish enabled)")

// Volleyball
MACRO_CONFIG_INT(ExVolleyBallBetterBall, ex_volleyball_better_ball, 1, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Make frozen players look more like volleyballs (0=Disabled, 1=Only volleyball maps, 2=Always)")
MACRO_CONFIG_STR(ExVolleyBallBetterBallSkin, ex_volleyball_better_ball_skin, 24, "beachball", CFGFLAG_CLIENT | CFGFLAG_SAVE | CFGFLAG_INSENSITIVE, "Player skin used for volleyball appearance")

// Mod

MACRO_CONFIG_INT(ExModWeapon, ex_mod_weapon, 0, 0, 1, CFGFLAG_CLIENT, "Command executed when pointing at someone and shooting (default kill, only works when remote console is authenticated)")
MACRO_CONFIG_STR(ExModWeaponCommand, ex_mod_weapon_command, 256, "rcon kill_pl", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Command executed by ex_mod_weapon, target id appended at end")

// Run on join
MACRO_CONFIG_STR(ExExecuteOnConnect, ex_execute_on_connect, 100, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Console command executed before connecting to server")
MACRO_CONFIG_STR(ExExecuteOnJoin, ex_execute_on_join, 100, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Console command executed after joining server")
MACRO_CONFIG_INT(ExExecuteOnJoinDelay, ex_execute_on_join_delay, 7, 7, 50000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tick delay before executing ex_execute_on_join")

// Custom Communities
MACRO_CONFIG_STR(ExCustomCommunitiesUrl, ex_custom_communities_url, 256, "https://raw.githubusercontent.com/TaterClient/ddnet-custom-communities/refs/heads/main/custom-communities-ddnet-info.json", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Custom community list fetch URL (must be https, leave empty to disable)")

// Discord RPC
MACRO_CONFIG_INT(ExDiscordRPC, ex_discord_rpc, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable Discord RPC (requires restart)") // broken

// UI Settings
MACRO_CONFIG_INT(ExUiShowTClient, ex_ui_show_tclient, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show TClient config variables")
MACRO_CONFIG_INT(ExUiShowDDNet, ex_ui_show_ddnet, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show DDNet config variables")
MACRO_CONFIG_INT(ExUiShowEx, ex_ui_show_ex, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show EXclient config variables")
MACRO_CONFIG_INT(ExUiCompactList, ex_ui_compact_list, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use compact list view for config variables")
MACRO_CONFIG_INT(ExUiOnlyModified, ex_ui_only_modified, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show only modified config variables")
