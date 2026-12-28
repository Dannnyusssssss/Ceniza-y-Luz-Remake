#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

#include "CenizaBootIntro.h"

/**
 * The short opening of each start of the game, over the Tinta: flakes of ash that fade, the logotype and the spark at the end of
 * its thread coming on; then the layer opens onto what is behind. The times and strengths are Ceniza::FBootIntro's; this only
 * draws them. It takes no input of its own: the host's input reader asks it to skip.
 */
class SCenizaBootIntro : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaBootIntro) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void Play(const Ceniza::FBootIntroOptions& Options, FSimpleDelegate InOnDone);

	void Skip() { Intro.Skip(); }

	bool IsPlaying() const { return Intro.IsRunning(); }

#if !UE_BUILD_SHIPPING
	/** Development: held still at a moment, for pictures; a negative one puts it away. */
	void DebugHold(const Ceniza::FBootIntroOptions& Options, double Seconds);
#endif

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override { return FVector2D::ZeroVector; }
	virtual FCursorReply OnCursorQuery(const FGeometry& MyGeometry, const FPointerEvent& CursorEvent) const override;

private:
	/** A flake of ash: where it starts and how it travels, in shares of the logotype's box. */
	struct FFlake
	{
		FVector2f Start;
		FVector2f Travel;
		float Size = 0.0f;
		bool bGlowing = false;
	};

	EActiveTimerReturnType Advance(double CurrentTime, float DeltaTime);
	void Close();

	Ceniza::FBootIntro Intro;
	TArray<FFlake> Flakes;
	FSimpleDelegate OnDone;
	/** Frames to stay as it starts: the first ones after loading are long. */
	int32 HeldFrames = 0;
	bool bTimer = false;
};
