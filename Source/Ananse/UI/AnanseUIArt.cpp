// Legend of Ananse

#include "AnanseUIArt.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	struct FEntry
	{
		TStrongObjectPtr<UTexture2D> Texture;
		TUniquePtr<FSlateBrush> Brush;
	};
	TMap<FString, FEntry>& Cache()
	{
		static TMap<FString, FEntry> Map;
		return Map;
	}

	FEntry* Find(const TCHAR* Name, const FString& Key, TFunctionRef<void(FSlateBrush&)> Setup)
	{
		if (FEntry* Found = Cache().Find(Key))
		{
			return Found->Texture.IsValid() ? Found : nullptr;
		}
		FEntry& E = Cache().Add(Key);
		const FString Path = FString::Printf(TEXT("/Game/Ananse/UI/Textures/%s.%s"), Name, Name);
		UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Tex)
		{
			return nullptr;
		}
		E.Texture.Reset(Tex);
		E.Brush = MakeUnique<FSlateBrush>();
		E.Brush->SetResourceObject(Tex);
		E.Brush->ImageSize = FVector2D(Tex->GetSizeX(), Tex->GetSizeY());
		E.Brush->DrawAs = ESlateBrushDrawType::Image;
		Setup(*E.Brush);
		return &E;
	}
}

namespace AnanseUIArt
{
	UTexture2D* Texture(const TCHAR* Name)
	{
		FEntry* E = Find(Name, Name, [](FSlateBrush&) {});
		return E ? E->Texture.Get() : nullptr;
	}

	const FSlateBrush* Image(const TCHAR* Name)
	{
		FEntry* E = Find(Name, Name, [](FSlateBrush&) {});
		return E ? E->Brush.Get() : nullptr;
	}

	const FSlateBrush* Box(const TCHAR* Name, float Margin)
	{
		FEntry* E = Find(Name, FString::Printf(TEXT("%s#box%.3f"), Name, Margin), [Margin](FSlateBrush& B)
		{
			B.DrawAs = ESlateBrushDrawType::Box;
			B.Margin = FMargin(Margin);
		});
		return E ? E->Brush.Get() : nullptr;
	}
}
