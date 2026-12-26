#pragma once

#include <base/system.h>
#include <engine/shared/datafile.h>
#include <game/mapitems.h>

#include <cstring>
#include <string_view>
#include <vector>

namespace EditorCollab
{
constexpr const char *MERGED_PATH = "exclient/runtime/editor/collab_merged.map";
constexpr const char *BASE_PATH = "exclient/runtime/editor/collab_base.map";

// Merge complete records, never individual bytes of a tile, quad or sound.
inline bool MergeRecords(const char *pBase, const char *pLocal, char *pRemote, size_t Size, size_t Stride, bool &Conflict)
{
	bool Changed = false;
	for(size_t i = 0; i < Size; i += Stride)
	{
		if(!std::memcmp(pLocal + i, pBase + i, Stride) || !std::memcmp(pLocal + i, pRemote + i, Stride))
			continue;
		if(std::memcmp(pRemote + i, pBase + i, Stride))
		{
			Conflict = true;
			continue;
		}
		std::memcpy(pRemote + i, pLocal + i, Stride);
		Changed = true;
	}
	return Changed;
}

inline bool MergeMaps(IStorage *pStorage, std::string_view BaseBytes, const char *pLocalPath, const char *pRemotePath, bool &Conflict)
{
	IOHANDLE File = pStorage->OpenFile(BASE_PATH, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	if(!File)
		return false;
	const auto Written = io_write(File, BaseBytes.data(), unsigned(BaseBytes.size()));
	if(io_close(File) || Written != BaseBytes.size())
		return false;

	CDataFileReader Base, Local, Remote;
	if(!Base.Open(pStorage, BASE_PATH, IStorage::TYPE_SAVE) ||
		!Local.Open(pStorage, pLocalPath, IStorage::TYPE_SAVE) ||
		!Remote.Open(pStorage, pRemotePath, IStorage::TYPE_SAVE))
		return false;
	if(Base.NumData() != Local.NumData() || Base.NumData() != Remote.NumData() ||
		Base.NumItems() != Local.NumItems() || Base.NumItems() != Remote.NumItems())
		return false;

	std::vector<size_t> vStrides(Base.NumData());
	auto Register = [&](int Index, size_t Stride) {
		if(Index >= 0 && Index < Base.NumData())
			vStrides[Index] = Stride;
	};
	bool Changed = false;
	for(int i = 0; i < Base.NumItems(); ++i)
	{
		int Type, Id, LocalType, LocalId, RemoteType, RemoteId;
		const auto *pBase = static_cast<const char *>(Base.GetItem(i, &Type, &Id));
		const auto *pLocal = static_cast<const char *>(Local.GetItem(i, &LocalType, &LocalId));
		auto *pRemote = static_cast<char *>(Remote.GetItem(i, &RemoteType, &RemoteId));
		const int Size = Base.GetItemSize(i);
		if(Type != LocalType || Type != RemoteType || Id != LocalId || Id != RemoteId ||
			Size < 0 || Size != Local.GetItemSize(i) || Size != Remote.GetItemSize(i))
			return false;
		if(!Size)
			continue;
		if(Type == MAPITEMTYPE_LAYER && Size >= int(sizeof(CMapItemLayer)))
		{
			const int Kind = reinterpret_cast<const CMapItemLayer *>(pBase)->m_Type;
			if(Kind == LAYERTYPE_TILES && Size >= int(sizeof(CMapItemLayerTilemap)))
			{
				const auto &Layer = *reinterpret_cast<const CMapItemLayerTilemap *>(pBase);
				for(const char *pItem : {pLocal, static_cast<const char *>(pRemote)})
				{
					const auto &Other = *reinterpret_cast<const CMapItemLayerTilemap *>(pItem);
					if(Other.m_Layer.m_Type != Kind || Other.m_Width != Layer.m_Width || Other.m_Height != Layer.m_Height ||
						Other.m_Flags != Layer.m_Flags || Other.m_Data != Layer.m_Data ||
						Other.m_Tele != Layer.m_Tele || Other.m_Front != Layer.m_Front || Other.m_Switch != Layer.m_Switch ||
						Other.m_Tune != Layer.m_Tune || Other.m_Speedup != Layer.m_Speedup)
						return false;
				}
				Register(Layer.m_Data, sizeof(CTile));
				if(Layer.m_Flags & TILESLAYERFLAG_FRONT) Register(Layer.m_Front, sizeof(CTile));
				if(Layer.m_Flags & TILESLAYERFLAG_TELE) Register(Layer.m_Tele, sizeof(CTeleTile));
				if(Layer.m_Flags & TILESLAYERFLAG_SPEEDUP) Register(Layer.m_Speedup, sizeof(CSpeedupTile));
				if(Layer.m_Flags & TILESLAYERFLAG_SWITCH) Register(Layer.m_Switch, sizeof(CSwitchTile));
				if(Layer.m_Flags & TILESLAYERFLAG_TUNE) Register(Layer.m_Tune, sizeof(CTuneTile));
			}
			else if(Kind == LAYERTYPE_QUADS && Size == sizeof(CMapItemLayerQuads))
				Register(reinterpret_cast<const CMapItemLayerQuads *>(pBase)->m_Data, sizeof(CQuad));
			else if(Kind == LAYERTYPE_SOUNDS && Size == sizeof(CMapItemLayerSounds))
				Register(reinterpret_cast<const CMapItemLayerSounds *>(pBase)->m_Data, sizeof(CSoundSource));
		}
		Changed |= MergeRecords(pBase, pLocal, pRemote, Size, Size, Conflict);
	}

	size_t Budget = 256u * 1024 * 1024;
	for(int i = 0; i < Base.NumData(); ++i)
	{
		const int Size = Base.GetDataSize(i);
		if(Size <= 0 || size_t(Size) > Budget || Size != Remote.GetDataSize(i) || Size != Local.GetDataSize(i))
			return false;
		Budget -= Size;
		const auto *pBase = static_cast<const char *>(Base.GetData(i));
		const auto *pLocal = static_cast<const char *>(Local.GetData(i));
		auto *pRemote = static_cast<char *>(Remote.GetData(i));
		const size_t Stride = vStrides[i] ? vStrides[i] : size_t(Size);
		if(!pBase || !pLocal || !pRemote || Size % Stride)
			return false;
		Changed |= MergeRecords(pBase, pLocal, pRemote, Size, Stride, Conflict);
	}
	if(!Changed)
		return false;
	CDataFileWriter Writer;
	if(!Writer.Open(pStorage, MERGED_PATH))
		return false;
	for(int i = 0; i < Remote.NumItems(); ++i)
	{
		int Type, Id;
		CUuid Uuid;
		const void *pItem = Remote.GetItem(i, &Type, &Id, &Uuid);
		if(Type != ITEMTYPE_EX && Writer.AddItem(Type, Id, Remote.GetItemSize(i), pItem, &Uuid) < 0)
			return false;
	}
	for(int i = 0; i < Remote.NumData(); ++i)
		if(Writer.AddData(Remote.GetDataSize(i), Remote.GetData(i)) != i)
			return false;
	return Writer.Finish();
}
}
