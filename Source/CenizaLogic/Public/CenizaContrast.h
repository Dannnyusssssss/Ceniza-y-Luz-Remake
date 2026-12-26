#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** Relative luminance (WCAG) of an opaque colour given in linear light, as the interface's colours are. */
	CENIZALOGIC_API double RelativeLuminance(const FLinearColor& Color);

	/** WCAG contrast ratio of two opaque colours, from 1 (the same) to 21 (black on white). */
	CENIZALOGIC_API double ContrastRatio(const FLinearColor& A, const FLinearColor& B);

	/** What is seen of Top (with its alpha) over an opaque Bottom. */
	CENIZALOGIC_API FLinearColor CompositeOver(const FLinearColor& Top, const FLinearColor& Bottom);
} // namespace Ceniza
