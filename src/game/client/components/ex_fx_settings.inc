void CMenus::RenderShaderEffects(CUIRect View)
{
	const bool CollectingMenuTextPlan = m_MenuTextPlanCollecting || Ui()->MeasurementOnly();
	const bool Interactive = !CollectingMenuTextPlan && !Ui()->RenderOnly();
	using namespace ExFx;
	static int s_Group = 0;
	static int s_aSelected[] = {Freeze, Hook, Gun, Shadow};
	static int s_Result = 0;
	constexpr int aStart[] = {Freeze, Hook, Gun, Shadow, Count};
	const char *apGroups[] = {Localize("Character"), Localize("Hook"), Localize("Weapons"), Localize("Extras")};
	const char *apEvents[] = {Localize("Freeze"),
		Localize("Unfreeze"),
		Localize("Death"),
		Localize("Respawn"),
		Localize("Teleport"),
		Localize("Pause"),
		Localize("Spectator mode"),
		Localize("Jump"),
		Localize("Landing"),
		Localize("Hammer hit"),
		Localize("Finish"),
		Localize("Hook chain"),
		Localize("Hook impact"),
		Localize("Hook retract"),
		Localize("Hook trail"),
		Localize("Hook tension"),
		Localize("Pistol flash"),
		Localize("Shotgun flash"),
		Localize("Grenade flash"),
		Localize("Laser flash"),
		Localize("Ninja strike"),
		Localize("Projectile trail"),
		Localize("Laser beam"),
		Localize("Explosion"),
		Localize("Wall impact"),
		Localize("Hammer swing"),
		Localize("Shell ejection"),
		Localize("Weapon switch"),
		Localize("Afterimage"),
		Localize("Orbitals"),
		Localize("Footsteps"),
		Localize("Ambient particles"),
		Localize("Dummy kill"),
		Localize("Paired emoticons")};
	const char *apStyles[] = {Localize("Lightning"),
		Localize("Pulse"),
		Localize("Plasma"),
		Localize("Tracer"),
		Localize("Flame"),
		Localize("Shockwave"),
		Localize("Vortex"),
		Localize("Black hole"),
		Localize("Hologram"),
		Localize("Crystal"),
		Localize("Crown"),
		Localize("Smoke"),
		Localize("Shards"),
		Localize("Pixels"),
		Localize("Butterflies"),
		Localize("Confetti"),
		Localize("Stars"),
		Localize("Hearts"),
		Localize("Petals"),
		Localize("Gems"),
		Localize("Fireflies")};
	static_assert(std::size(apEvents) == Count && std::size(apStyles) == Styles);
	static CButtonContainer s_aButtons[96];
	auto Button = [&](int Id, CUIRect Rect, const char *pText, bool Active = false) {
		Rect.Margin(1.6f, &Rect);
		const float Size = std::min(11.0f, Rect.h * 0.57f);
		const float Font = Size * std::min(1.0f, (Rect.w - 8) / std::max(1.0f, TextRender()->TextWidth(Size, pText)));
		return DoButton_Menu(&s_aButtons[Id], pText, Active, &Rect, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, Rect.h / 2, 0, ColorRGBA(1, 1, 1, 0.5f), nullptr, Font) && Interactive;
	};
	auto Row = [](CUIRect &Area, float Height) {
		CUIRect Result;
		Area.HSplitTop(Height, &Result, &Area);
		return Result;
	};
	auto Cell = [](CUIRect Rect, int Index, int N) {
		Rect.w /= N;
		Rect.x += Index * Rect.w;
		return Rect;
	};
	View.Margin(5, &View);
	const float H = std::min(27.0f, (View.h - 30) / 16.0f);
	CUIRect Header = Row(View, H);
	CUIRect Master = Cell(Header, 0, 3), Sync = Cell(Header, 1, 3);
	Master.VMargin(6, &Master);
	Sync.VMargin(6, &Sync);
	if(DoButton_CheckBox(&ExFx::Enabled, Localize("Shader effects"), ExFx::Enabled, &Master) && Interactive)
		ExFx::Enabled ^= 1;
	if(DoButton_CheckBox(&Share, Localize("Steam sharing"), Share, &Sync) && Interactive)
		Share ^= 1;
	const char *apFilters[] = {Localize("All players"), Localize("Friends only"), Localize("Team only"), Localize("Only me")};
	if(Button(2, Cell(Header, 2, 3), apFilters[Filter]))
		Filter = (Filter + 1) % 4;
	CUIRect Categories = Row(View, H);
	for(int i = 0; i < 4; ++i)
		if(Button(3 + i, Cell(Categories, i, 4), apGroups[i], s_Group == i))
			s_Group = i;
	View.HSplitTop(6, nullptr, &View);
	CUIRect Left, Right;
	View.VSplitLeft(View.w * 0.36f, &Left, &Right);
	Right.VSplitLeft(7, nullptr, &Right);
	for(auto *pPanel : {&Left, &Right})
	{
		pPanel->Draw(ColorRGBA(0, 0, 0, 0.26f), IGraphics::CORNER_ALL, 16);
		pPanel->Margin(7, pPanel);
	}
	int &Event = s_aSelected[s_Group];
	for(int i = aStart[s_Group]; i < aStart[s_Group + 1]; ++i)
	{
		CUIRect Entry = Row(Left, H);
		CUIRect Mark;
		Entry.VSplitRight(H, &Entry, &Mark);
		if(Button(10 + i, Entry, apEvents[i], Event == i))
			Event = i;
		auto &Rate = Local[i].m_Rate;
		static int s_aSavedRate[ExFx::Count] = {};
		Mark.Margin(H * 0.24f, &Mark);
		const auto Fill = color_cast<ColorRGBA>(ColorHSLA(Local[i].m_From));
		Mark.Draw(Rate ? Fill : ColorRGBA(1, 1, 1, 0.15f), IGraphics::CORNER_ALL, Mark.h / 2);
		if(Interactive && Ui()->DoButtonLogic(&s_aSavedRate[i], Rate != 0, &Mark, BUTTONFLAG_LEFT))
		{
			if(Rate)
			{
				s_aSavedRate[i] = Rate;
				Rate = 0;
			}
			else
				Rate = s_aSavedRate[i] ? s_aSavedRate[i] : 80;
		}
	}
	auto &S = Local[Event];
	CUIRect Title = Row(Right, H);
	Ui()->DoLabel(&Title, apEvents[Event], std::min(14.0f, H * 0.55f), TEXTALIGN_MC);
	CUIRect Preview = Row(Right, Right.h - 10 * H);
	Preview.Margin(3, &Preview);
	Preview.Draw(ColorRGBA(0.04f, 0.045f, 0.075f, 0.82f), IGraphics::CORNER_ALL, 12);
	if(!Graphics()->HasProceduralRing())
		Ui()->DoLabel(&Preview, Localize("Shader unavailable"), 10, TEXTALIGN_MC);
	else if(!S.m_Rate)
		Ui()->DoLabel(&Preview, Localize("Disabled"), 10, TEXTALIGN_MC);
	else if(!CollectingMenuTextPlan)
	{
		const bool IsLine = Linear(Event);
		const float Size = std::min(Preview.w, Preview.h) * S.m_Size * 0.005f;
		const float T = Phase(S.m_Time * 0.01f);
		Draw(Graphics(), S, Preview.Center(), IsLine ? vec2(Preview.w * 0.84f, Size * 0.5f) : vec2(Size, Size), 0, T, IsLine || Event == Orbit || Event == Ambient ? 1.0f : 1 - 0.55f * T * T, true);
	}
	CUIRect StylesRow = Row(Right, H);
	const int Begin = Linear(Event) ? 0 : Wave;
	const int End = Linear(Event) ? Wave : Styles;
	const bool Back = Button(46, Cell(StylesRow, 0, 5), "<");
	CUIRect StyleLabel = Cell(StylesRow, 1, 5);
	StyleLabel.w *= 3;
	const bool Next = Button(47, StyleLabel, apStyles[S.m_Style]) || Button(48, Cell(StylesRow, 4, 5), ">");
	if(Next || Back)
		S.m_Style = Begin + (S.m_Style - Begin + (Back ? -1 : 1) + End - Begin) % (End - Begin);
	auto Slider = [&](int &Value, const char *pLabel, int Min, int Max, const char *pSuffix) {
		auto Rect = Row(Right, H);
		Rect.HMargin(2, &Rect);
		Ui()->DoScrollbarOption(&Value, &Value, &Rect, pLabel, Min, Max, &CUi::ms_LinearScrollbarScale, 0, pSuffix);
	};
	Slider(S.m_Size, Localize("Size"), 25, 200, "%");
	Slider(S.m_Rate, Localize("Intensity"), 0, 100, "%");
	int Milliseconds = S.m_Time * 10;
	auto Duration = Row(Right, H);
	Duration.HMargin(2, &Duration);
	if(Ui()->DoScrollbarOption(&S.m_Time, &Milliseconds, &Duration, Localize("Duration"), 100, 2000, &CUi::ms_LinearScrollbarScale, 0, Localize(" ms")) && Interactive)
		S.m_Time = (Milliseconds + 5) / 10;
	Slider(S.m_Alpha, Localize("Opacity"), 0, 100, "%");
	Slider(S.m_Glow, Localize("Glow"), 0, 100, "%");
	CUIRect Sharing = Row(Right, H);
	if(Button(49, Cell(Sharing, 0, 2), Localize("Share this effect"), S.m_Share))
		S.m_Share ^= 1;
	if(Button(50, Cell(Sharing, 1, 2), Localize("Reset effect")))
		S = Defaults()[Event];
	CUIRect Colors = Row(Right, H);
	CUIRect First = Cell(Colors, 0, 4), Last = Cell(Colors, 1, 4);
	First.Margin(2, &First);
	Last.Margin(2, &Last);
	DoButton_ColorPicker(&First, &S.m_From, false);
	DoButton_ColorPicker(&Last, &S.m_To, false);
	if(Button(51, Cell(Colors, 1, 2), Localize("Apply colors to all")))
	{
		for(auto &Entry : Local)
		{
			Entry.m_From = S.m_From;
			Entry.m_To = S.m_To;
		}
	}
	CUIRect Codes = Row(Right, H);
	if(Button(55, Cell(Codes, 0, 2), Localize("Copy preset")))
	{
		Input()->SetClipboardText(Export().c_str());
		s_Result = 1;
	}
	if(Button(56, Cell(Codes, 1, 2), Localize("Paste preset")))
		s_Result = Import(Input()->GetClipboardText()) ? 2 : 3;
	const char *apResults[] = {Localize("Zero intensity disables the effect"), Localize("Preset copied"), Localize("Preset applied"), Localize("Invalid preset")};
	Ui()->DoLabel(&Right, Share && !ExPeers::Enabled ? Localize("Enable synchronization in Gameplay") : apResults[s_Result], 9, TEXTALIGN_MC);
}