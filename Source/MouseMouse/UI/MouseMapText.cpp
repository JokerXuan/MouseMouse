#include "UI/MouseMapText.h"

#include "Framework/Application/SlateApplication.h"
#include "Internationalization/StringTableRegistry.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	FName LoadMapTable()
	{
		FString Language;
		if (!FParse::Value(FCommandLine::Get(), TEXT("MouseMapLanguage="), Language))
		{
			GConfig->GetString(TEXT("MouseMouse.MapText"), TEXT("Language"), Language, GGameIni);
		}
		Language.TrimStartAndEndInline();
		if (Language.Equals(TEXT("en"), ESearchCase::IgnoreCase) || Language.StartsWith(TEXT("en-")))
		{
			LOCTABLE_FROMFILE_GAME("MouseMapEn", "MouseMapEn", "MouseGame/Localization/Map/en.csv");
			return TEXT("MouseMapEn");
		}

		LOCTABLE_FROMFILE_GAME("MouseMapZh", "MouseMapZh", "MouseGame/Localization/Map/zh-Hans.csv");
		return TEXT("MouseMapZh");
	}
}

FText MouseMapText::Get(const FString& Key)
{
	if (Key.IsEmpty())
	{
		return FText::GetEmpty();
	}
	static const FName TableId = LoadMapTable();
	return FText::FromStringTable(TableId, Key);
}

UMouseMapTextComponent::UMouseMapTextComponent()
{
	SetWidgetSpace(EWidgetSpace::World);
	SetDrawSize(FVector2D(512, 112));
	SetBlendMode(EWidgetBlendMode::Transparent);
	SetManuallyRedraw(true);
	SetTickMode(ETickMode::Disabled);
	SetTickWhenOffscreen(true);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetCastShadow(false);
	SetWindowFocusable(false);
}

void UMouseMapTextComponent::ConfigurePanel()
{
	bPanel = true;
	SetDrawSize(FVector2D(768, 312));
	SetRelativeScale3D(FVector(.12));
}

void UMouseMapTextComponent::OnRegister()
{
	Super::OnRegister();
	DrawCaption();
}

void UMouseMapTextComponent::SetCaption(const FText& InCaption)
{
	if (!Caption.EqualTo(InCaption))
	{
		Caption = InCaption;
		DrawCaption();
	}
}

void UMouseMapTextComponent::DrawCaption()
{
	if (!IsRegistered() || IsRunningCommandlet() || IsRunningDedicatedServer() ||
		!FSlateApplication::IsInitialized())
	{
		return;
	}

	if (Caption.IsEmpty())
	{
		SetSlateWidget(nullptr);
		RequestRenderUpdate();
		return;
	}

	// Allow longer translations to shrink within the original plate or door.
	TSharedRef<SWidget> Text = SNew(SScaleBox)
		.Stretch(EStretch::ScaleToFit)
		[
			SNew(STextBlock)
			.Text(Caption)
			.Justification(ETextJustify::Center)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 52))
			.ColorAndOpacity(FLinearColor(1.f, .95f, .81f))
			.ShadowOffset(FVector2D(2, 3))
			.ShadowColorAndOpacity(FLinearColor(0.f, .02f, .05f, .85f))
		];
	if (bPanel)
	{
		Text = SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(.012f, .02f, .05f, .88f))
			.Padding(12.f)
			[Text];
	}
	SetSlateWidget(Text);
	RequestRenderUpdate();
}

AMouseMapSign::AMouseMapSign()
{
	Lettering = CreateDefaultSubobject<UMouseMapTextComponent>(TEXT("Lettering"));
	SetRootComponent(Lettering);
}

void AMouseMapSign::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	Lettering->SetCaption(MouseMapText::Get(LabelKey));
}

void AMouseMapSign::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Lettering->SetCaption(MouseMapText::Get(LabelKey));
}
