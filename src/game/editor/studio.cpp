#include "studio.h"

#include "editor.h"
#include "editor_actions.h"
#include "mapitems/image.h"
#include "mapitems/layer_front.h"
#include "mapitems/layer_game.h"
#include "mapitems/layer_group.h"
#include "mapitems/layer_speedup.h"
#include "mapitems/layer_switch.h"
#include "mapitems/layer_tele.h"
#include "mapitems/layer_tune.h"
#include "mapitems/map.h"
#include "steam_collab.h"

#include <base/io.h>
#include <base/secure.h>

#include <engine/serverbrowser.h>
#include <engine/shared/config.h>
#include <engine/storage.h>

#include <game/client/components/local_server.h>
#include <game/client/components/steam_game.h>
#include <game/localization.h>

#include <array>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace EditorStudio
{
	namespace
	{
		using Id = ExPeers::Id;
		constexpr int CHANNEL = 18472;
		constexpr size_t MAX_BYTES = 192 * 1024;
		constexpr int SLOTS = 12;
		struct CMark
		{
			Id m_User = 0;
			int m_Group = 0, m_X = 0, m_Y = 0, m_W = 0, m_H = 0;
			unsigned m_Number = 0;
			char m_aName[32]{};
			char m_aText[112]{};
			int m_Done = 0;
			bool Valid() const
			{
				return m_Group >= 0 && m_Group < 65536 && std::abs((double)m_X) < 1000000 && std::abs((double)m_Y) < 1000000 &&
				       m_W > 0 && m_W <= 100000 && m_H > 0 && m_H <= 100000 && !m_aName[31] && !m_aText[111] &&
				       str_utf8_check(m_aName) && str_utf8_check(m_aText);
			}
			bool Hits(const CMark &B) const
			{
				return m_Group == B.m_Group && m_X < B.m_X + B.m_W && B.m_X < m_X + m_W && m_Y < B.m_Y + B.m_H && B.m_Y < m_Y + m_H;
			}
		};
		struct CBoard
		{
			CMark m_aLocks[4]{};
			CMark m_aNotes[32]{};
			char m_aTest[13]{};
			unsigned m_Next = 0;
		};
		struct CState
		{
			CBoard m_Board;
			bool m_Open = false, m_Pinned = true, m_TestClick = false;
			float m_Slide = 0;
			int64_t m_LastFrame = 0;
			unsigned m_Chosen = 0;
			bool m_Reveal = false;
			CMark m_Selection;
			Id m_Follow = 0;
			int m_Tab = 0, m_Page = 0, m_Slot = 0;
			std::string m_Message, m_Inbox, m_TestPath, m_TestMap, m_OwnCode;
			bool m_Saving = false, m_Start = false, m_Testing = false;
			std::set<Id> m_Sent;
			int64_t m_Expires[4]{};
			std::string m_Room;
		};
		std::map<CEditorMap *, CState> s_Maps;
		std::array<std::string, SLOTS> s_aLibrary;
		bool s_Loaded = false;
		CLocalServer *s_pServer = nullptr;
		bool Online(CEditor &E)
		{
			return E.IsCollabMapActive() && E.m_CollabState == CEditor::ECollabState::CONNECTED && E.m_pSteamCollab;
		}
		CMark Region(int Group, CUIRect R)
		{
			CMark M;
			M.m_Group = Group;
			M.m_X = (int)std::floor(R.x / 32);
			M.m_Y = (int)std::floor(R.y / 32);
			M.m_W = std::max(1, (int)std::ceil((R.x + R.w) / 32) - M.m_X);
			M.m_H = std::max(1, (int)std::ceil((R.y + R.h) / 32) - M.m_Y);
			return M;
		}
		void Center(CEditor &E, int Group, vec2 Pos)
		{
			if((size_t)Group >= E.Map()->m_vpGroups.size())
				return;
			float aBounds[4];
			E.Map()->m_vpGroups[Group]->Mapping(aBounds);
			E.MapView()->OffsetEditor(Pos - vec2(aBounds[0] + aBounds[2], aBounds[1] + aBounds[3]) * 0.5f);
		}

		bool Send(Id To, char Kind, const void *pData, size_t Size)
		{
			auto &T = ExPeers::EditorTransport;
			if(!T.m_pNetwork || !T.Allowed(To) || T.m_Editor.size() != 14 || Size > MAX_BYTES)
				return false;
			std::string Packet = T.m_Editor + "S1" + Kind;
			Packet.append((const char *)pData, Size);
			return T.Send(T.m_pNetwork, To, Packet.data(), (uint32_t)Packet.size(), 2, CHANNEL);
		}

		void Change(CState &S, Id User, char Kind, CMark M)
		{
			if(!M.Valid())
				return;
			M.m_User = User;
			str_sanitize_cc(M.m_aName);
			str_sanitize_cc(M.m_aText);
			auto &B = S.m_Board;
			if(Kind == 'L')
			{
				int Slot = -1;
				for(int i = 0; i < 4; ++i)
				{
					const auto &Lock = B.m_aLocks[i];
					if(Lock.m_User == User)
						Slot = i;
					else if(!Lock.m_User && Slot == -1)
						Slot = i;
					else if(Lock.m_User && Lock.Hits(M))
						return;
				}
				if(Slot < 0)
					return;
				B.m_aLocks[Slot] = M;
				S.m_Expires[Slot] = time_get() + 180 * time_freq();
			}
			else if(Kind == 'U')
			{
				for(auto &Lock : B.m_aLocks)
					if(Lock.m_User == User)
						Lock = {};
			}
			else if(Kind == 'N' && M.m_aText[0])
			{
				for(auto &Note : B.m_aNotes)
					if(!Note.m_Number)
					{
						M.m_Number = ++B.m_Next;
						M.m_Done = 0;
						Note = M;
						S.m_Sent.clear();
						return;
					}
				S.m_Message = Localize("Delete a finished note first");
				return;
			}
			else if(Kind == 'D' || Kind == 'X')
			{
				for(auto &Note : B.m_aNotes)
					if(Note.m_Number && Note.m_Number == M.m_Number)
					{
						if(Kind == 'D')
							Note.m_Done = !Note.m_Done;
						else if(Note.m_User == User || User == ExPeers::EditorTransport.m_Self)
							Note = {};
					}
			}
			else
				return;
			S.m_Sent.clear();
		}

		void Request(CEditor &E, char Kind, CMark M)
		{
			auto &T = ExPeers::EditorTransport;
			str_copy(M.m_aName, g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : "Player");
			if(!Online(E) || E.m_pSteamCollab->m_Host)
				Change(s_Maps[E.Map()], T.m_Self, Kind, M);
			else
				Send(T.Owner(T.m_pMatch, T.m_Lobby), Kind, &M, sizeof(M));
		}

		// Blueprints contain bounded tile arrays only. Never load a map or resource path supplied by a peer.
		std::string Encode(CEditor &E, const char *pName)
		{
			const auto &Layers = E.m_pBrush->m_vpLayers;
			if(Layers.empty() || Layers.size() > 12)
				return {};
			char aName[40]{};
			str_copy(aName, pName[0] ? pName : "Blueprint");
			std::string Data("EXB1");
			Data.append(aName, sizeof(aName));
			Data += (char)Layers.size();
			for(const auto &pLayer : Layers)
			{
				auto *p = dynamic_cast<CLayerTiles *>(pLayer.get());
				if(!p || p->m_Width < 1 || p->m_Height < 1 || p->m_Width > 255 || p->m_Height > 255)
					return {};
				const size_t Count = p->m_Width * p->m_Height;
				const char Type = p->m_HasTele ? 'T' : p->m_HasSwitch ? 'S' :
							       p->m_HasSpeedup        ? 'V' :
							       p->m_HasTune           ? 'U' :
							       p->m_HasGame           ? 'G' :
							       p->m_HasFront          ? 'F' :
											'A';
				Data += Type;
				Data += (char)p->m_Width;
				Data += (char)p->m_Height;
				for(size_t i = 0; i < Count; ++i)
				{
					Data += (char)p->m_pTiles[i].m_Index;
					Data += (char)p->m_pTiles[i].m_Flags;
				}
				auto Append = [&](auto *pExtra) { Data.append((const char *)pExtra, Count * sizeof(*pExtra)); };
				if(Type == 'T')
					Append(static_cast<CLayerTele *>(p)->m_pTeleTile);
				if(Type == 'S')
					Append(static_cast<CLayerSwitch *>(p)->m_pSwitchTile);
				if(Type == 'V')
					Append(static_cast<CLayerSpeedup *>(p)->m_pSpeedupTile);
				if(Type == 'U')
					Append(static_cast<CLayerTune *>(p)->m_pTuneTile);
				if(Data.size() > MAX_BYTES)
					return {};
			}
			return Data;
		}

		bool Decode(const std::string &Data, CEditor *pEditor = nullptr)
		{
			if(Data.size() < 48 || Data.size() > MAX_BYTES || Data.compare(0, 4, "EXB1") || Data[43] || !str_utf8_check(Data.c_str() + 4))
				return false;
			const int Layers = (unsigned char)Data[44];
			if(Layers < 1 || Layers > 12)
				return false;
			auto *pMap = pEditor ? pEditor->m_pToolsMap.get() : nullptr;
			auto Brush = pMap ? std::make_shared<CLayerGroup>(pMap) : nullptr;
			size_t Offset = 45;
			for(int i = 0; i < Layers; ++i)
			{
				if(Offset + 3 > Data.size())
					return false;
				const char Type = Data[Offset++];
				const int W = (unsigned char)Data[Offset++];
				const int H = (unsigned char)Data[Offset++];
				const size_t Count = W * H;
				const size_t Extra = Type == 'T' ? sizeof(CTeleTile) : Type == 'S' ? sizeof(CSwitchTile) :
									       Type == 'V'         ? sizeof(CSpeedupTile) :
									       Type == 'U'         ? sizeof(CTuneTile) :
												     0;
				if(!Count || !Type || !std::strchr("TSVUGFA", Type) || Offset + Count * (2 + Extra) > Data.size())
					return false;
				if(Brush)
				{
					std::shared_ptr<CLayerTiles> p;
					const auto *pExtra = Data.data() + Offset + 2 * Count;
					auto Add = [&](auto pLayer, auto *pTiles) {
						std::memcpy(pTiles, pExtra, Count * sizeof(*pTiles));
						p = pLayer;
					};
					if(Type == 'T')
					{
						auto L = std::make_shared<CLayerTele>(pMap, W, H);
						Add(L, L->m_pTeleTile);
						L->m_TeleNumber = pEditor->m_TeleNumber;
						L->m_TeleCheckpointNumber = pEditor->m_TeleCheckpointNumber;
					}
					else if(Type == 'S')
					{
						auto L = std::make_shared<CLayerSwitch>(pMap, W, H);
						Add(L, L->m_pSwitchTile);
						L->m_SwitchNumber = pEditor->m_SwitchNumber;
						L->m_SwitchDelay = pEditor->m_SwitchDelay;
					}
					else if(Type == 'V')
					{
						auto L = std::make_shared<CLayerSpeedup>(pMap, W, H);
						Add(L, L->m_pSpeedupTile);
						L->m_SpeedupAngle = pEditor->m_SpeedupAngle;
						L->m_SpeedupMaxSpeed = pEditor->m_SpeedupMaxSpeed;
						L->m_SpeedupForce = pEditor->m_SpeedupForce;
					}
					else if(Type == 'U')
					{
						auto L = std::make_shared<CLayerTune>(pMap, W, H);
						Add(L, L->m_pTuneTile);
						L->m_TuningNumber = pEditor->m_TuningNumber;
					}
					else if(Type == 'G')
						p = std::make_shared<CLayerGame>(pMap, W, H);
					else if(Type == 'F')
						p = std::make_shared<CLayerFront>(pMap, W, H);
					else
						p = std::make_shared<CLayerTiles>(pMap, W, H);
					for(size_t n = 0; n < Count; ++n)
					{
						p->m_pTiles[n].m_Index = (unsigned char)Data[Offset + n * 2];
						p->m_pTiles[n].m_Flags = (unsigned char)Data[Offset + n * 2 + 1] & (TILEFLAG_XFLIP | TILEFLAG_YFLIP | TILEFLAG_ROTATE);
					}
					if(Type == 'A')
						if(auto Target = std::dynamic_pointer_cast<CLayerTiles>(pEditor->Map()->SelectedLayerType(0, LAYERTYPE_TILES)))
							p->m_Image = Target->m_Image;
					Brush->AddLayer(p);
				}
				Offset += Count * (2 + Extra);
			}
			if(Offset != Data.size())
				return false;
			if(Brush)
				pEditor->m_pBrush = Brush;
			return true;
		}

		std::string SlotPath(int Slot)
		{
			return "blueprints/slot-" + std::to_string(Slot + 1) + ".exb";
		}

		void LoadLibrary(IStorage *pStorage)
		{
			if(s_Loaded)
				return;
			s_Loaded = true;
			for(int i = 0; i < SLOTS; ++i)
			{
				IOHANDLE File = pStorage->OpenFile(SlotPath(i).c_str(), IOFLAG_READ, IStorage::TYPE_SAVE);
				if(!File)
					continue;
				const int64_t N = io_length(File);
				if(N > 0 && N <= (int64_t)MAX_BYTES)
				{
					std::string Data((size_t)N, 0);
					if(io_read(File, Data.data(), (unsigned)N) == N && Decode(Data))
						s_aLibrary[i] = std::move(Data);
				}
				io_close(File);
			}
		}

		bool Store(IStorage *pStorage, int Slot, const std::string &Data)
		{
			if(!Decode(Data))
				return false;
			pStorage->CreateFolder("blueprints", IStorage::TYPE_SAVE);
			const std::string Path = SlotPath(Slot);
			const std::string Tmp = Path + ".tmp";
			IOHANDLE File = pStorage->OpenFile(Tmp.c_str(), IOFLAG_WRITE, IStorage::TYPE_SAVE);
			if(!File)
				return false;
			bool Ok = io_write(File, Data.data(), (unsigned)Data.size()) == Data.size();
			if(io_close(File) || !Ok || !pStorage->RenameFile(Tmp.c_str(), Path.c_str(), IStorage::TYPE_SAVE))
				return false;
			s_aLibrary[Slot] = Data;
			return true;
		}

		void Sync(CEditor &E, CState &S)
		{
			auto &T = ExPeers::EditorTransport;
			if(!T.m_Lobby || !T.m_pNetwork || T.m_InvalidSince)
				return;
			const Id Owner = T.Owner(T.m_pMatch, T.m_Lobby);
			const bool Host = E.m_pSteamCollab->m_Host;
			if(!Owner || Host != (Owner == T.m_Self))
				return;
			static std::array<char, MAX_BYTES + 17> s_aPacket;
			for(int i = 0; i < 20; ++i)
			{
				Id From = 0;
				uint32_t Size = 0;
				if(!T.Read(T.m_pNetwork, s_aPacket.data(), (uint32_t)s_aPacket.size(), &Size, &From, CHANNEL))
					break;
				if(Size < 17 || Size > s_aPacket.size() || !T.Allowed(From) || std::memcmp(s_aPacket.data(), E.m_aCollabRoomCode, 14) || std::memcmp(s_aPacket.data() + 14, "S1", 2))
					continue;
				const char Kind = s_aPacket[16];
				const char *pData = s_aPacket.data() + 17;
				Size -= 17;
				if(Kind == 'B')
				{
					std::string Data(pData, Size);
					if(Decode(Data))
					{
						S.m_Inbox = std::move(Data);
						S.m_Message = Localize("New blueprint received");
					}
				}
				else if(Host && Size == sizeof(CMark))
				{
					CMark M;
					std::memcpy(&M, pData, sizeof(M));
					Change(S, From, Kind, M);
				}
				else if(!Host && From == Owner && Kind == 'A' && Size == sizeof(CBoard))
				{
					CBoard Board;
					std::memcpy(&Board, pData, sizeof(Board));
					bool Valid = !Board.m_aTest[12];
					for(auto &M : Board.m_aLocks)
						Valid &= !M.m_User || M.Valid();
					for(auto &M : Board.m_aNotes)
						Valid &= !M.m_Number || M.Valid();
					if(Valid)
						S.m_Board = Board;
				}
			}
			if(!Host)
				return;
			for(int i = 0; i < 4; ++i)
			{
				auto &L = S.m_Board.m_aLocks[i];
				if(L.m_User && (time_get() >= S.m_Expires[i] || (L.m_User != T.m_Self && !T.Allowed(L.m_User))))
				{
					L = {};
					S.m_Sent.clear();
				}
			}
			const char *pCode = S.m_Testing && g_SteamGame.m_Host && g_SteamGame.Ready() ? g_SteamGame.Code() : "";
			if(str_comp(S.m_Board.m_aTest, pCode))
			{
				str_copy(S.m_Board.m_aTest, pCode);
				S.m_Sent.clear();
			}
			for(auto It = S.m_Sent.begin(); It != S.m_Sent.end();)
				if(!T.Allowed(*It))
					It = S.m_Sent.erase(It);
				else
					++It;
			for(Id User : T.m_vUsers)
				if(!S.m_Sent.count(User) && Send(User, 'A', &S.m_Board, sizeof(S.m_Board)))
					S.m_Sent.insert(User);
		}
	}

	void Forget(CEditorMap *pMap)
	{
		s_Maps.erase(pMap);
	}

	void ResetRoom(CEditorMap *pMap)
	{
		if(!pMap)
			return;
		auto &S = s_Maps[pMap];
		S.m_Board = {};
		S.m_Room.clear();
		S.m_Follow = 0;
		S.m_Sent.clear();
		S.m_Inbox.clear();
	}

	void Select(CEditor &E, CUIRect Area)
	{
		s_Maps[E.Map()].m_Selection = Region(E.Map()->m_SelectedGroup, Area);
	}

	bool CanApply(CEditor &E, const IEditorAction *pAction)
	{
		if(!Online(E))
			return true;
		const auto *pBrush = dynamic_cast<const CEditorBrushDrawAction *>(pAction);
		if(!pBrush)
			return true;
		const auto &F = pBrush->Footprint();
		CMark M;
		M.m_Group = F.m_Group;
		M.m_X = F.m_X;
		M.m_Y = F.m_Y;
		M.m_W = F.m_W;
		M.m_H = F.m_H;
		for(const auto &Lock : s_Maps[E.Map()].m_Board.m_aLocks)
			if(Lock.m_User && Lock.m_User != ExPeers::EditorTransport.m_Self && Lock.Hits(M))
				return false;
		return true;
	}

	bool Locked(CEditor &E, CUIRect Area)
	{
		if(!Online(E))
			return false;
		const auto M = Region(E.Map()->m_SelectedGroup, Area);
		for(const auto &L : s_Maps[E.Map()].m_Board.m_aLocks)
			if(L.m_User && L.m_User != ExPeers::EditorTransport.m_Self && L.Hits(M))
				return true;
		return false;
	}

	void Saved(CEditor &E, const char *pPath, bool Success)
	{
		for(auto &[pMap, S] : s_Maps)
			if(S.m_Saving && S.m_TestPath == pPath)
			{
				S.m_Saving = false;
				S.m_Start = Success && E.Map() == pMap && g_Config.m_ClEditor;
				if(!S.m_Start)
					S.m_Message = Localize("Playtest cancelled");
			}
	}

	void Update(CEditor &E, CLocalServer &Server)
	{
		s_pServer = &Server;
		// OnUpdate switches between the game and editor. Keep the relay alive in both.
		if(g_Config.m_ClEditor && g_SteamGame.Active())
			Server.Update();
		auto &S = s_Maps[E.Map()];
		if(S.m_Testing && (!g_SteamGame.m_Host || S.m_OwnCode != g_SteamGame.Code()))
			S.m_Testing = false;
		if(S.m_Start)
		{
			S.m_Start = false;
			if(S.m_Testing && g_SteamGame.m_Host && E.Client()->RconAuthed() && E.Client()->ServerAddress() && net_addr_is_local(E.Client()->ServerAddress()) && !str_comp(E.Client()->ServerInfo().m_aMap, S.m_TestMap.c_str()))
				E.Client()->Rcon("hot_reload");
			else
			{
				if(Server.IsServerRunning() || !g_SteamGame.Begin(nullptr))
				{
					S.m_Message = Localize("Stop the local server or check Steam");
					return;
				}
				const std::string MapArg = "sv_map " + S.m_TestMap;
				if(!Server.RunServer({"sv_register 0", "bindaddr 127.0.0.1", "sv_port 0", "sv_test_cmds 1", MapArg.c_str()}, true))
				{
					g_SteamGame.Stop();
					S.m_Message = Localize("Server could not be started");
					return;
				}
				S.m_OwnCode = g_SteamGame.Code();
				S.m_Testing = true;
			}
			E.OnClose();
			g_Config.m_ClEditor = 0;
			return;
		}
		if(!Online(E))
			return;
		if(S.m_Room != E.m_aCollabRoomCode)
		{
			if(!E.m_pSteamCollab->m_Host)
				S.m_Board = {};
			S.m_Room = E.m_aCollabRoomCode;
			S.m_Sent.clear();
		}
		Sync(E, S);
		if(S.m_Follow && g_Config.m_ClEditor)
		{
			const auto &Cursors = E.m_pSteamCollab->m_Cursors;
			const auto It = Cursors.find(S.m_Follow);
			if(!ExPeers::EditorTransport.Allowed(S.m_Follow))
				S.m_Follow = 0;
			else if(It != Cursors.end() && E.Map()->m_MapViewState.m_ActiveOp == CMapView::EActiveOp::NONE)
				Center(E, It->second.m_Group, It->second.m_Pos);
		}
	}

	using namespace FontIcons;
	namespace
	{
		const ColorRGBA Accent(.61f, .55f, 1.f), Mint(.28f, .88f, .69f), Muted(.72f, .76f, .86f), White(1, 1, 1, 1);
		void Text(CEditor &E, CUIRect R, const char *p, float Size = 10, ColorRGBA C = White, int Align = TEXTALIGN_ML)
		{
			if(R.w <= 0)
				return;
			SLabelProperties Props;
			Props.m_MaxWidth = R.w;
			Props.m_EllipsisAtEnd = true;
			E.TextRender()->TextColor(C);
			E.Ui()->DoLabel(&R, p, Size, Align, Props);
			E.TextRender()->TextColor(White);
		}
		void Icon(CEditor &E, CUIRect R, const char *p, ColorRGBA Color = White, float Size = 11)
		{
			E.TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
			Text(E, R, p, Size, Color, TEXTALIGN_MC);
			E.TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		}
		ColorRGBA UserColor(CEditor &E, Id User)
		{
			if(Online(E))
			{
				if(User == ExPeers::EditorTransport.m_Self)
					return CSteamCollab::Color(CSteamCollab::s_Color);
				auto &C = E.m_pSteamCollab->m_Cursors;
				auto I = C.find(User);
				if(I != C.end())
					return CSteamCollab::Color(I->second.m_Color);
			}
			return Accent;
		}
		void Avatar(CEditor &E, CUIRect R, Id User, const char *pName)
		{
			const auto C = UserColor(E, User);
			R.Draw(C, IGraphics::CORNER_ALL, R.h / 2);
			R.Margin(1.3f, &R);
			R.Draw(ColorRGBA(.11f, .12f, .19f), IGraphics::CORNER_ALL, R.h / 2);
			if(pName && *pName)
			{
				int End = str_utf8_forward(pName, 0);
				char aFirst[8]{};
				str_copy(aFirst, pName, std::min(End + 1, 8));
				Text(E, R, aFirst, R.h * .66f, C, TEXTALIGN_MC);
			}
			else
				Icon(E, R, FONT_ICON_USER, C, R.h * .55f);
		}
		bool Action(CEditor &E, const void *pId, CUIRect R, const char *pIcon, bool Selected, const char *pTip, ColorRGBA Color = Accent)
		{
			R.Margin(1, &R);
			R.Draw(Color.WithAlpha(Selected ? .36f : E.Ui()->MouseHovered(&R) ? .24f :
											    .095f),
				IGraphics::CORNER_ALL, 5);
			Icon(E, R, pIcon, Selected ? Color : White, std::min(R.h * .63f, 12.f));
			return E.DoButtonLogic(pId, 0, &R, BUTTONFLAG_LEFT, pTip);
		}
		CUIRect Bounds(CEditor &E, const CMark &M)
		{
			if((size_t)M.m_Group >= E.Map()->m_vpGroups.size())
				return {};
			float a[4];
			E.Map()->m_vpGroups[M.m_Group]->Mapping(a);
			if(a[2] <= a[0] || a[3] <= a[1])
				return {};
			auto Screen = *E.Ui()->Screen();
			float X = Screen.w / (a[2] - a[0]), Y = Screen.h / (a[3] - a[1]);
			return {(M.m_X * 32.f - a[0]) * X, (M.m_Y * 32.f - a[1]) * Y, M.m_W * 32.f * X, M.m_H * 32.f * Y};
		}
		CUIRect Pin(CEditor &E, const CMark &M)
		{
			auto R = Bounds(E, M);
			if(!R.w)
				return {};
			return {R.x - 9, R.y - 16, 18, 18};
		}
		void Preview(CEditor &E, const std::string &D, CUIRect R)
		{
			if(D.empty())
				return;
			const int W = (unsigned char)D[46], H = (unsigned char)D[47];
			auto *G = E.Graphics();
			IGraphics::CTextureHandle Texture;
			switch(D[45])
			{
			case 'G': Texture = E.GetEntitiesTexture(); break;
			case 'F': Texture = E.GetFrontTexture(); break;
			case 'T': Texture = E.GetTeleTexture(); break;
			case 'V': Texture = E.GetSpeedupTexture(); break;
			case 'S': Texture = E.GetSwitchTexture(); break;
			case 'U': Texture = E.GetTuneTexture(); break;
			default:
				if(auto L = std::dynamic_pointer_cast<CLayerTiles>(E.Map()->SelectedLayerType(0, LAYERTYPE_TILES)))
					if((size_t)L->m_Image < E.Map()->m_vpImages.size())
						Texture = E.Map()->m_vpImages[L->m_Image]->m_Texture;
			}
			float Size = std::min(R.w / W, R.h / H);
			auto Top = R.Center() - vec2(W, H) * (Size * .5f);
			int Step = std::max(1, (std::max(W, H) + 63) / 64);
			if(Texture.IsValid())
				G->TextureSet(Texture);
			else
				G->TextureClear();
			G->QuadsBegin();
			if(!Texture.IsValid())
				G->SetColor(.67f, .77f, .98f, 1);
			for(int y = 0; y < H; y += Step)
				for(int x = 0; x < W; x += Step)
				{
					int Offset = 48 + 2 * (y * W + x);
					int Idx = (unsigned char)D[Offset], Flags = D[Offset + 1];
					if(!Idx)
						continue;
					if(Texture.IsValid())
					{
						float U = (Idx % 16) / 16.f, V = (Idx / 16) / 16.f;
						float Left = U + .0005f, Right = U + .062f, TopV = V + .0005f, Bottom = V + .062f;
						if(Flags & TILEFLAG_XFLIP)
							std::swap(TopV, Bottom);
						if(Flags & TILEFLAG_YFLIP)
							std::swap(Left, Right);
						if(Flags & TILEFLAG_ROTATE)
							G->QuadsSetSubsetFree(Left, Bottom, Left, TopV, Right, TopV, Right, Bottom);
						else
							G->QuadsSetSubset(Left, TopV, Right, Bottom);
					}
					IGraphics::CQuadItem Q(Top.x + x * Size, Top.y + y * Size, Size * std::min(W - x, Step), Size * std::min(H - y, Step));
					G->QuadsDrawTL(&Q, 1);
				}
			G->QuadsEnd();
			G->TextureClear();
		}
	}
	void Toolbar(CEditor &E, CUIRect &Bar)
	{
		if(E.m_Mode != MODE_LAYERS || E.m_ShowPicker)
			return;
		auto &S = s_Maps[E.Map()];
		static int s_Open, s_Test, s_aPeer[3];
		CUIRect R;
		if(Bar.w < 42)
			return;
		Bar.VSplitLeft(std::min(63.f, Bar.w - 21), &R, &Bar);
		R.Margin(1, &R);
		R.Draw(Accent.WithAlpha(S.m_Open ? .46f : .18f), IGraphics::CORNER_ALL, 5);
		Text(E, R, Localize("Studio", "Editor"), 10, White, TEXTALIGN_MC);
		if(E.DoButtonLogic(&s_Open, 0, &R, BUTTONFLAG_LEFT, nullptr))
			S.m_Open = !S.m_Open;
		Bar.VSplitLeft(20, &R, &Bar);
		if(Action(E, &s_Test, R, FONT_ICON_PLAY, true, Localize("Live playtest · Ctrl+Shift+E to return"), Mint))
		{
			S.m_TestClick = true;
			S.m_Open = true;
			S.m_Tab = 0;
		}
		if(!Online(E))
			return;
		int i = 0;
		for(Id User : ExPeers::EditorTransport.m_vUsers)
		{
			if(i >= 3 || Bar.w < 48)
				break;
			Bar.VSplitLeft(20, &R, &Bar);
			R.Margin(1, &R);
			auto &C = E.m_pSteamCollab->m_Cursors;
			auto It = C.find(User);
			const char *pName = It != C.end() ? It->second.m_Name.c_str() : nullptr;
			Avatar(E, R, User, pName);
			if(S.m_Follow == User)
				Icon(E, {R.x + 10, R.y + 10, 10, 10}, FONT_ICON_EYE, Mint, 8);
			if(E.DoButtonLogic(&s_aPeer[i++], 0, &R, BUTTONFLAG_LEFT, pName))
				S.m_Follow = S.m_Follow == User ? 0 : User;
		}
	}
	CUIRect Layout(CEditor &E, CUIRect &Canvas)
	{
		auto &S = s_Maps[E.Map()];
		auto Now = time_get();
		float Delta = std::clamp((Now - S.m_LastFrame) / (float)time_freq(), 0.f, .05f);
		S.m_LastFrame = Now;
		S.m_Slide = std::clamp(S.m_Slide + (S.m_Open ? 1.f : -1.f) * Delta * 6.f, 0.f, 1.f);
		float W = std::clamp(Canvas.w * .36f, 244.f, 315.f);
		W = std::min(W, Canvas.w - 30.f);
		if(!S.m_Slide || W < 185.f)
			return {};
		float Offset = W * S.m_Slide * S.m_Slide * (3 - 2 * S.m_Slide);
		Canvas.w -= Offset;
		return {Canvas.x + Canvas.w, Canvas.y, W, Canvas.h};
	}
	bool HitNote(CEditor &E, const CUIRect &)
	{
		auto &S = s_Maps[E.Map()];
		if(E.m_Dialog != DIALOG_NONE || E.Ui()->IsPopupOpen() || E.Map()->m_MapViewState.m_ActiveOp != CMapView::EActiveOp::NONE)
			return false;
		int Index = 0;
		for(const auto &N : S.m_Board.m_aNotes)
			if(N.m_Number)
			{
				auto R = Pin(E, N);
				if(R.w && E.Ui()->MouseInside(&R))
				{
					if(E.Ui()->MouseButtonClicked(0))
					{
						S.m_Chosen = N.m_Number;
						S.m_Tab = 3;
						S.m_Open = true;
						S.m_Page = Index / 4;
						S.m_Reveal = true;
						S.m_Message.clear();
					}
					return true;
				}
				Index++;
			}
		return false;
	}
	void Render(CEditor &E, const CUIRect &View)
	{
		if(E.m_ShowPicker)
			return;
		auto &S = s_Maps[E.Map()];
		E.Ui()->ClipEnable(&View);
		for(const auto &L : S.m_Board.m_aLocks)
			if(L.m_User)
			{
				auto R = Bounds(E, L);
				if(!R.w)
					continue;
				auto C = UserColor(E, L.m_User);
				R.Draw(C.WithAlpha(.1f), 0, 0);
				for(float x = std::max(View.x, R.x); x < std::min(R.x + R.w, View.x + View.w); x += 9)
					for(float y : {R.y, R.y + R.h})
						CUIRect{x, y, std::min(5.f, R.x + R.w - x), 1.3f}.Draw(C, 0, 0);
				for(float y = std::max(View.y, R.y); y < std::min(R.y + R.h, View.y + View.h); y += 9)
					for(float x : {R.x, R.x + R.w})
						CUIRect{x, y, 1.3f, std::min(5.f, R.y + R.h - y)}.Draw(C, 0, 0);
				CUIRect Badge{R.x, R.y - 20, 109, 18}, Symbol;
				Badge.Draw(ColorRGBA(.065f, .07f, .11f, .95f), IGraphics::CORNER_ALL, 5);
				Badge.VSplitLeft(20, &Symbol, &Badge);
				Icon(E, Symbol, FONT_ICON_LOCK, C, 9);
				Text(E, Badge, L.m_aName, 10, C);
			}
		for(const auto &N : S.m_Board.m_aNotes)
			if(N.m_Number)
			{
				auto R = Pin(E, N);
				if(!R.w)
					continue;
				auto C = N.m_Done ? Mint : UserColor(E, N.m_User);
				R.Draw(C, IGraphics::CORNER_ALL, 9);
				R.Margin(1.3f, &R);
				R.Draw(ColorRGBA(.09f, .10f, .16f), IGraphics::CORNER_ALL, 8);
				Icon(E, R, N.m_Done ? FONT_ICON_CHECK : FONT_ICON_COMMENT, C, 9);
				if(E.Ui()->MouseInside(&R))
				{
					CUIRect Tip{std::clamp(R.x, View.x, std::max(View.x, View.x + View.w - 190)), R.y < View.y + 44 ? R.y + 20 : R.y - 42, 190, 40}, Header;
					Tip.Draw(ColorRGBA(.065f, .07f, .12f, .96f), IGraphics::CORNER_ALL, 7);
					Tip.VMargin(7, &Tip);
					Tip.HSplitTop(19, &Header, &Tip);
					Text(E, Header, N.m_aName, 10, C);
					Text(E, Tip, N.m_aText);
				}
			}
		E.Ui()->ClipDisable();
	}
	void Panel(CEditor &E, CUIRect View)
	{
		auto &S = s_Maps[E.Map()];
		auto &T = ExPeers::EditorTransport;
		bool Room = Online(E);
		bool Active = E.m_Dialog == DIALOG_NONE && !E.Ui()->IsPopupOpen() && S.m_Open;
		static int s_aIds[6][48]{}, s_Pin, s_Close;
		static CLineInputBuffered<112> s_Note;
		static CLineInputBuffered<40> s_Name;
		if(!S.m_Pinned && S.m_Slide == 1 && Active && E.Ui()->MouseButtonClicked(0) && !E.Ui()->MouseInside(&View) && E.Ui()->MouseY() > View.y)
			S.m_Open = false;
		View.Margin(4, &View);
		E.Ui()->RenderGaussianBlur(View, 1.f, IGraphics::CORNER_ALL, 13);
		View.Draw(ColorRGBA(.07f, .075f, .125f, .86f), IGraphics::CORNER_ALL, 13);
		View.Margin(9, &View);
		auto Row = [&](float H = 25.f) {CUIRect R;View.HSplitTop(H,&R,&View);return R; };
		auto Part = [](CUIRect R, int i, int Count) {R.w/=Count;R.x+=R.w*i;return R; };
		auto Button = [&](int Index, CUIRect R, const char *pLabel, bool Enabled = true, bool Selected = false) {
			R.Margin(1.5f, &R);
			auto C = S.m_Tab == 0 && Index == 5 ? Mint : Accent;
			bool Hover = Enabled && E.Ui()->MouseHovered(&R);
			R.Draw(Selected || Hover || (S.m_Tab == 0 && Index == 5 && Enabled) ? C.WithAlpha(Hover ? .36f : .23f) : White.WithAlpha(Enabled ? .085f : .035f), IGraphics::CORNER_ALL, 6);
			CUIRect Name;
			R.VMargin(3, &Name);
			Text(E, Name, pLabel, 10, Enabled ? White : Muted.WithAlpha(.52f), TEXTALIGN_MC);
			return Active && Enabled && E.DoButtonLogic(&s_aIds[S.m_Tab][Index], Selected, &R, BUTTONFLAG_LEFT, pLabel);
		};
		auto Label = [&](CUIRect R, const char *pText) { Text(E, R, pText, 10, Muted); };
		CUIRect Header = Row(25), PinRect, Close;
		Header.VSplitRight(24, &Header, &Close);
		Header.VSplitRight(24, &Header, &PinRect);
		Text(E, Header, Localize("Studio", "Editor"), 15);
		if(Action(E, &s_Pin, PinRect, FONT_ICON_BOOKMARK, S.m_Pinned, Localize("Pin panel")))
			S.m_Pinned = !S.m_Pinned;
		if(Action(E, &s_Close, Close, FONT_ICON_XMARK, false, Localize("Close")))
			S.m_Open = false;
		Row(6);
		const char *apTabs[] = {Localize("Team", "Editor"), Localize("History", "Editor"), Localize("Blueprints"), Localize("Comments")};
		const char *apIcons[] = {FONT_ICON_USERS, FONT_ICON_UNDO, FONT_ICON_LAYER_GROUP, FONT_ICON_COMMENT};
		auto Tabs = Row(40);
		for(int i = 0; i < 4; i++)
		{
			auto Tab = Part(Tabs, i, 4);
			Tab.Margin(1, &Tab);
			bool Current = S.m_Tab == i;
			Tab.Draw(Current ? Accent.WithAlpha(.26f) : White.WithAlpha(E.Ui()->MouseHovered(&Tab) ? .13f : .045f), IGraphics::CORNER_ALL, 7);
			CUIRect Symbol, Caption;
			Tab.HSplitTop(21, &Symbol, &Caption);
			Icon(E, Symbol, apIcons[i], Current ? Accent : Muted);
			Text(E, Caption, apTabs[i], 9, Current ? White : Muted, TEXTALIGN_MC);
			if(Active && E.DoButtonLogic(&s_aIds[5][i], Current, &Tab, BUTTONFLAG_LEFT, apTabs[i]))
			{
				S.m_Tab = i;
				S.m_Page = 0;
				S.m_Message.clear();
			}
		}
		Row(6);
		if(!S.m_Message.empty())
		{
			CUIRect Message;
			View.HSplitBottom(22, &View, &Message);
			Text(E, Message, S.m_Message.c_str(), 10, Mint);
		}
		static CScrollRegion s_aScroll[4];
		auto &Scroll = s_aScroll[S.m_Tab];
		CScrollRegionParams Params;
		Params.m_ScrollbarThickness = 5;
		Params.m_ScrollbarMargin = 1;
		Params.m_ScrollUnit = 32;
		Scroll.Begin(&View, &Params);
		const float Height = View.h;
		View.h = 1000;
		auto Content = [&]() {
			char aText[256];
			const auto Pager = [&](int Count, int Rows) {
				const int Pages = std::max(1, (Count + Rows - 1) / Rows);
				S.m_Page = std::clamp(S.m_Page, 0, Pages - 1);
				if(Pages == 1)
				{
					Row(5);
					return;
				}
				const auto R = Row();
				if(Button(42, Part(R, 0, 3), "<", S.m_Page > 0))
					--S.m_Page;
				if(Button(43, Part(R, 2, 3), ">", S.m_Page + 1 < Pages))
					++S.m_Page;
				str_format(aText, sizeof(aText), "%d / %d", S.m_Page + 1, Pages);
				const auto Mid = Part(R, 1, 3);
				E.Ui()->DoLabel(&Mid, aText, 11, TEXTALIGN_MC);
			};
			if(S.m_Tab == 0)
			{
				Label(Row(18), Localize("Live playtest · Ctrl+Shift+E to return"));
				const auto Test = Row(31);
				const bool Quick = S.m_TestClick;
				S.m_TestClick = false;
				if(Quick && Room && !E.m_pSteamCollab->m_Host && !S.m_Board.m_aTest[0])
					S.m_Message = Localize("Waiting for the host");
				if(Room && !E.m_pSteamCollab->m_Host)
				{
					if((Quick && S.m_Board.m_aTest[0] && !g_SteamGame.Active()) || Button(5, Test, S.m_Board.m_aTest[0] ? Localize("Join playtest") : Localize("Waiting for the host"), S.m_Board.m_aTest[0] && !g_SteamGame.Active()))
					{
						if(g_SteamGame.Begin(S.m_Board.m_aTest))
						{
							E.OnClose();
							g_Config.m_ClEditor = 0;
							return;
						}
						S.m_Message = Localize("Check Steam");
					}
				}
				else
				{
					const bool Running = S.m_Testing && g_SteamGame.m_Host;
					if((Quick && !S.m_Saving && !S.m_Start && !E.IsSaving(E.Map())) || Button(5, Running ? Part(Test, 0, 2) : Test, S.m_Saving ? Localize("Saving…") : Running ? Localize("Reload and play") :
																								     Localize("Start playtest"),
														   !S.m_Saving && !S.m_Start && !E.IsSaving(E.Map())))
					{
						if(!Running)
						{
							if(g_SteamGame.Active() || !ExPeers::RelayTransport.m_pNetwork || !s_pServer || s_pServer->IsServerRunning())
							{
								S.m_Message = Localize("Stop the local server or check Steam");
								return;
							}
							char aSuffix[13];
							secure_random_password(aSuffix, sizeof(aSuffix), 12);
							S.m_TestMap = std::string("ex-test-") + aSuffix;
							S.m_TestPath = "maps/" + S.m_TestMap + ".map";
						}
						if((!Running && E.Storage()->FileExists(S.m_TestPath.c_str(), IStorage::TYPE_SAVE)) || !E.Save(S.m_TestPath.c_str()))
							S.m_Message = Localize("Playtest cancelled");
						else
							S.m_Saving = true;
					}
					if(Running && Button(6, Part(Test, 1, 2), Localize("Stop playtest"), !S.m_Saving && s_pServer))
					{
						s_pServer->KillServer();
						S.m_Testing = false;
						E.Storage()->RemoveFile(S.m_TestPath.c_str(), IStorage::TYPE_SAVE);
					}
				}
				Row(10);
				Label(Row(21), Localize("Drag to select tiles before locking · 3 min"));
				const auto Locks = Row();
				const auto &Selection = S.m_Selection;
				bool Mine = false, Conflict = false;
				for(const auto &L : S.m_Board.m_aLocks)
					if(L.m_User)
					{
						Mine |= L.m_User == T.m_Self;
						Conflict |= L.m_User != T.m_Self && L.Hits(Selection);
					}
				if(Button(7, Part(Locks, 0, 2), Localize("Lock selection"), Room && Selection.Valid() && !Conflict))
					Request(E, 'L', Selection);
				if(Button(8, Part(Locks, 1, 2), Localize("Unlock"), Room && Mine))
					Request(E, 'U', Selection);
				Row(10);
				Label(Row(24), Room ? Localize("Follow creator") : Localize("Open Collaboration to work with other players"));
				if(Room)
				{
					int i = 0;
					for(Id User : T.m_vUsers)
					{
						if(i >= 3)
							break;
						const auto It = E.m_pSteamCollab->m_Cursors.find(User);
						const bool Following = S.m_Follow == User;
						auto R = Row(35);
						R.HMargin(2, &R);
						R.Draw(White.WithAlpha(.05f), IGraphics::CORNER_ALL, 7);
						CUIRect Name, Peer;
						Part(R, 0, 2).VSplitLeft(31, &Peer, &Name);
						Peer.Margin(4, &Peer);
						Avatar(E, Peer, User, It != E.m_pSteamCollab->m_Cursors.end() ? It->second.m_Name.c_str() : nullptr);
						if(It != E.m_pSteamCollab->m_Cursors.end())
							Label(Name, It->second.m_Name.c_str());
						else
						{
							str_format(aText, sizeof(aText), "Steam · %llu", (unsigned long long)User);
							Label(Name, aText);
						}
						if(Button(10 + i++, Part(R, 1, 2), Following ? Localize("Stop following") : Localize("Follow"), true, Following))
							S.m_Follow = Following ? 0 : User;
					}
					if(S.m_Board.m_aTest[0])
					{
						str_format(aText, sizeof(aText), "%s   %s", Localize("Steam server code"), S.m_Board.m_aTest);
						Label(Row(), aText);
					}
				}
			}
			else if(S.m_Tab == 1)
			{
				auto &History = E.Map()->m_EditorHistory;
				const auto &Actions = History.m_vpUndoActions;
				const int Count = (int)Actions.size();
				Label(Row(18), Localize("Revert independent strokes without losing later edits"));
				if(!Count)
				{
					Icon(E, Row(50), FONT_ICON_UNDO, Muted, 20);
					Text(E, Row(), Localize("No edits yet"), 11, Muted, TEXTALIGN_MC);
					return;
				}
				Pager(Count, 5);
				for(int i = 0; i < 5 && S.m_Page * 5 + i < Count; ++i)
				{
					const int Index = Count - 1 - S.m_Page * 5 - i;
					auto Brush = std::dynamic_pointer_cast<CEditorBrushDrawAction>(Actions[Index]);
					CUIRect Preview, Name, Revert;
					auto R = Row(51);
					R.HMargin(2, &R);
					R.Draw(White.WithAlpha(.055f), IGraphics::CORNER_ALL, 7);
					CUIRect{R.x + 3, R.y - 2, 1, R.h + 4}.Draw(Accent.WithAlpha(.35f), 0, 0);
					CUIRect{R.x, R.y + R.h * .5f - 3.5f, 7, 7}.Draw(Index == Count - 1 ? Mint : Accent, IGraphics::CORNER_ALL, 3.5f);
					R.Margin(4, &R);
					R.VSplitLeft(62, &Preview, &R);
					R.VSplitRight(31, &Name, &Revert);
					CUIRect Detail;
					Name.HSplitBottom(18, &Name, &Detail);
					Text(E, Name, Actions[Index]->DisplayText());
					str_format(aText, sizeof(aText), "%s  ·  %s", Actions[Index]->m_aTime, Actions[Index]->m_aAuthor);
					Text(E, Detail, aText, 9, Muted);
					Revert.HMargin(5, &Revert);
					bool Safe = Index == Count - 1;
					if(Brush)
					{
						const auto &F = Brush->Footprint();
						Preview.Margin(3, &Preview);
						Preview.Draw(ColorRGBA(.06f, .07f, .12f, .72f), IGraphics::CORNER_ALL, 4);
						for(int y = 0; y < 10; ++y)
							for(int x = 0; x < 16; ++x)
								if(F.m_aPixels[y][x])
									CUIRect{Preview.x + 4 + x * 3.f, Preview.y + 2 + y * 3.f, 3, 3}.Draw(ColorRGBA(.38f, .86f, .98f), 0, 0);
						Safe = F.m_W && F.m_H;
						for(int j = Index + 1; Safe && j < Count; ++j)
						{
							auto Later = std::dynamic_pointer_cast<CEditorBrushDrawAction>(Actions[j]);
							if(!Later)
								Safe = false;
							else
							{
								const auto &B = Later->Footprint();
								Safe = B.m_Group != F.m_Group || B.m_X >= F.m_X + F.m_W || F.m_X >= B.m_X + B.m_W || B.m_Y >= F.m_Y + F.m_H || F.m_Y >= B.m_Y + B.m_H;
							}
						}
						Safe &= CanApply(E, Brush.get());
					}
					if(!Brush)
						Icon(E, Preview, FONT_ICON_LAYER_GROUP, Muted, 14);
					if(!Safe)
						Icon(E, Revert, FONT_ICON_LOCK, Muted, 10);
					else if(Action(E, &s_aIds[1][10 + i], Revert, FONT_ICON_UNDO, false, Localize("Revert")))
					{
						if(Index == Count - 1)
							History.Undo();
						else if(Brush)
							History.Execute(Brush->Inverse());
						return;
					}
				}
			}

			else if(S.m_Tab == 2)
			{
				LoadLibrary(E.Storage());
				auto &Data = s_aLibrary[S.m_Slot];
				const float CellH = std::clamp((Height - 150) / 4.f, 42.f, 78.f);
				for(int j = 0; j < 4; ++j)
				{
					auto Line = Row(CellH);
					for(int k = 0; k < 3; ++k)
					{
						int Slot = j * 3 + k;
						auto Cell = Part(Line, k, 3);
						Cell.Margin(2, &Cell);
						auto &D = s_aLibrary[Slot];
						bool Current = Slot == S.m_Slot;
						Cell.Draw(Current ? Accent.WithAlpha(.33f) : White.WithAlpha(E.Ui()->MouseHovered(&Cell) ? .14f : .06f), IGraphics::CORNER_ALL, 7);

						if(D.empty())
							Icon(E, Cell, FONT_ICON_PLUS, Muted.WithAlpha(.55f), 10);
						else
						{
							CUIRect Tiles, Caption;
							Cell.HSplitBottom(15, &Tiles, &Caption);
							Tiles.Margin(4, &Tiles);
							Preview(E, D, Tiles);
							Caption.VMargin(3, &Caption);
							Text(E, Caption, D.c_str() + 4, 9, White, TEXTALIGN_MC);
						}
						if(Active && E.DoButtonLogic(&s_aIds[4][Slot], Current, &Cell, BUTTONFLAG_LEFT, D.empty() ? nullptr : D.c_str() + 4))
						{
							S.m_Slot = Slot;
							s_Name.Set(D.empty() ? "" : D.c_str() + 4);
							S.m_Message.clear();
						}
					}
				}
				if(Data.empty())
					Label(Row(21), Localize("Select tiles and save your brush"));
				else
				{
					str_format(aText, sizeof(aText), "%s   ·   %d × %d", Data.c_str() + 4, (unsigned char)Data[46], (unsigned char)Data[47]);
					Label(Row(21), aText);
				}
				const auto Field = Row(23);
				E.DoEditBox(&s_Name, &Field, 11, IGraphics::CORNER_ALL, Localize("Blueprint name"));
				const auto Tools = Row(27);
				if(Button(6, Part(Tools, 0, 3), Data.empty() ? Localize("Save brush") : Localize("Replace"), !E.m_pBrush->IsEmpty()))
				{
					const auto New = Encode(E, s_Name.GetString());
					S.m_Message = Store(E.Storage(), S.m_Slot, New) ? Localize("Blueprint saved") : Localize("Use a smaller tile brush");
				}
				if(Button(7, Part(Tools, 1, 3), Localize("Use brush"), !Data.empty()) && Decode(Data, &E))
					return;
				if(Button(8, Part(Tools, 2, 3), Localize("Share"), Room && !Data.empty() && !T.m_vUsers.empty()))
				{
					bool Sent = true;
					for(Id User : T.m_vUsers)
						Sent &= Send(User, 'B', Data.data(), Data.size());
					S.m_Message = Sent ? Localize("Blueprint sent") : Localize("Could not send blueprint");
				}
				if(!S.m_Inbox.empty())
				{
					Label(Row(18), S.m_Inbox.c_str() + 4);
					const auto Inbox = Row();
					if(Button(9, Part(Inbox, 0, 2), Localize("Use received brush")) && Decode(S.m_Inbox, &E))
						return;
					if(Button(10, Part(Inbox, 1, 2), Localize("Save to empty slot"), Data.empty()) && Store(E.Storage(), S.m_Slot, S.m_Inbox))
						S.m_Inbox.clear();
				}
			}
			else
			{
				Label(Row(18), Localize("Leave a note at the center of the view"));
				CUIRect Field, Add;
				Row().VSplitRight(75, &Field, &Add);
				E.DoEditBox(&s_Note, &Field, 11, IGraphics::CORNER_ALL, Localize("Comment"));
				if(Button(4, Add, Localize("Add"), s_Note.GetString()[0] && E.Map()->SelectedGroup()))
				{
					float a[4];
					E.Map()->SelectedGroup()->Mapping(a);
					auto M = Region(E.Map()->m_SelectedGroup, {(a[0] + a[2]) * .5f, (a[1] + a[3]) * .5f, 1, 1});
					str_copy(M.m_aText, s_Note.GetString());
					Request(E, 'N', M);
					s_Note.Set("");
				}
				std::vector<CMark> vNotes;
				for(const auto &N : S.m_Board.m_aNotes)
					if(N.m_Number)
						vNotes.push_back(N);
				if(vNotes.empty())
				{
					Icon(E, Row(50), FONT_ICON_COMMENT, Muted, 20);
					Text(E, Row(), Localize("No comments yet"), 11, Muted, TEXTALIGN_MC);
					return;
				}
				Pager((int)vNotes.size(), 4);
				for(int i = 0; i < 4 && S.m_Page * 4 + i < (int)vNotes.size(); ++i)
				{
					const auto &N = vNotes[S.m_Page * 4 + i];
					CUIRect AuthorRect, Go, Done, Remove;
					const float TextHeight = std::max(12.f, E.TextRender()->TextBoundingBox(10, N.m_aText, -1, View.w - 12).m_H);
					auto R = Row(45 + TextHeight);
					R.HMargin(2, &R);
					if(S.m_Reveal && N.m_Number == S.m_Chosen)
					{
						Scroll.AddRect(R, true);
						S.m_Reveal = false;
					}
					R.Draw(N.m_Number == S.m_Chosen ? Accent.WithAlpha(.22f) : White.WithAlpha(.055f), IGraphics::CORNER_ALL, 7);
					R.Margin(4, &R);
					CUIRect Body;
					R.HSplitBottom(TextHeight + 9, &R, &Body);
					E.TextRender()->TextColor(N.m_Done ? Muted : White);
					E.TextRender()->Text(Body.x + 2, Body.y + 4, 10, N.m_aText, Body.w - 4);
					E.TextRender()->TextColor(White);
					R.VSplitRight(26, &R, &Remove);
					R.VSplitRight(72, &R, &Done);
					R.VSplitRight(28, &AuthorRect, &Go);
					str_format(aText, sizeof(aText), "%s  ·  %d, %d", N.m_aName, N.m_X, N.m_Y);
					Text(E, AuthorRect, aText, 9, UserColor(E, N.m_User));
					if(Action(E, &s_aIds[3][8 + i * 3], Go, FONT_ICON_EYE, false, Localize("Go")))
					{
						S.m_Follow = 0;
						Center(E, N.m_Group, vec2(N.m_X * 32.f + 16, N.m_Y * 32.f + 16));
						return;
					}
					if(Button(9 + i * 3, Done, N.m_Done ? Localize("Reopen") : Localize("Done"), true, N.m_Done != 0))
						Request(E, 'D', N);
					if(Button(10 + i * 3, Remove, "×", !Room || E.m_pSteamCollab->m_Host || N.m_User == T.m_Self))
						Request(E, 'X', N);
				}
			}
		};
		Content();
		Scroll.AddRect(Row(2));
		Scroll.End();
	}
}
