#pragma once

#include "CoreMinimal.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// Part mesh paths baked by Content/Python/setup_assets.py into
// Content/Imported/manifest.txt ("folder<TAB>objectpath" per line).
// Used instead of runtime AssetRegistry queries, which race BeginPlay.
inline TArray<FString> PB_GetPartPaths(const FString& Folder)
{
	static TMap<FString, TArray<FString>> Cache;
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		TArray<FString> Lines;
		FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectContentDir() + TEXT("Imported/manifest.txt")));
		for (const FString& Line : Lines)
		{
			FString Left, Right;
			if (Line.Split(TEXT("\t"), &Left, &Right))
			{
				Cache.FindOrAdd(Left.TrimStartAndEnd()).Add(Right.TrimStartAndEnd());
			}
		}
	}
	const TArray<FString>* Found = Cache.Find(Folder);
	return Found ? *Found : TArray<FString>();
}
