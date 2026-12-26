#include "CenizaContrast.h"

namespace Ceniza
{
	double RelativeLuminance(const FLinearColor& Color)
	{
		const auto Channel = [](float Value) { return static_cast<double>(FMath::Clamp(Value, 0.0f, 1.0f)); };
		return 0.2126 * Channel(Color.R) + 0.7152 * Channel(Color.G) + 0.0722 * Channel(Color.B);
	}

	double ContrastRatio(const FLinearColor& A, const FLinearColor& B)
	{
		const double First = RelativeLuminance(A);
		const double Second = RelativeLuminance(B);
		return (FMath::Max(First, Second) + 0.05) / (FMath::Min(First, Second) + 0.05);
	}

	FLinearColor CompositeOver(const FLinearColor& Top, const FLinearColor& Bottom)
	{
		const float Alpha = FMath::Clamp(Top.A, 0.0f, 1.0f);
		return FLinearColor(
			FMath::Lerp(Bottom.R, Top.R, Alpha), FMath::Lerp(Bottom.G, Top.G, Alpha), FMath::Lerp(Bottom.B, Top.B, Alpha), 1.0f);
	}
} // namespace Ceniza
