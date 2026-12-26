#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	struct FGameCatalog;

	/** The part of ValidateCatalog about the shapes of the zones, the abilities, the shrines and the bosses. */
	void CheckCatalogShapes(const FGameCatalog& Catalog, TArray<FString>& Errors);
} // namespace Ceniza
