#include "UI/MouseCrewCustomization.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Viewport.h"
#include "MouseMouseCharacter.h"
#include "MouseMousePlayerController.h"
#include "Styling/CoreStyle.h"

namespace
{
	struct FSection
	{
		EMouseSlot Type;
		const TCHAR* Title;
	};

	const FSection Sections[] = {
		{EMouseSlot::Head, TEXT("头型")}, {EMouseSlot::Eyes, TEXT("眼睛")}, {EMouseSlot::Brows, TEXT("眉毛")},
		{EMouseSlot::Nose, TEXT("鼻子")}, {EMouseSlot::Mouth, TEXT("嘴巴")}, {EMouseSlot::Hair, TEXT("发型")},
		{EMouseSlot::Upper, TEXT("上衣")}, {EMouseSlot::Lower, TEXT("裤子")}, {EMouseSlot::Shoes, TEXT("鞋子")},
		{EMouseSlot::Gloves, TEXT("手套")}, {EMouseSlot::Hat, TEXT("饰品")}
	};

	FString Label(EMouseSlot Type)
	{
		switch (Type)
		{
		case EMouseSlot::Body: return TEXT("身体");
		case EMouseSlot::Glasses: return TEXT("眼镜");
		case EMouseSlot::Ears: return TEXT("耳饰");
		case EMouseSlot::Beard: return TEXT("胡子");
		case EMouseSlot::Chest: return TEXT("胸饰");
		case EMouseSlot::Backpack: return TEXT("背包");
		case EMouseSlot::Waist: return TEXT("腰饰");
		default:
			for (const auto& Section : Sections)
			{
				if (Section.Type == Type) { return Section.Title; }
			}
			return {};
		}
	}

	FLinearColor RGB(const TCHAR* Hex)
	{
		return FLinearColor::FromSRGBColor(FColor::FromHex(Hex));
	}

	const FLinearColor Ink = RGB(TEXT("173A44"));
	const FLinearColor Teal = RGB(TEXT("096C6C"));
	const FLinearColor Cream = RGB(TEXT("FFFBEE"));

	UMouseCrewButton* Button(UWidgetTree& Tree, const FString& Text, FLinearColor Fill, FLinearColor Foreground,
		bool bActive, TFunction<void()> Click, float Radius = 14, int Size = 18)
	{
		auto* Btn = Tree.ConstructWidget<UMouseCrewButton>();
		const auto Edge = bActive ? Ink : RGB(TEXT("D7E2D9"));
		FButtonStyle Style;
		Style.SetNormal(FSlateRoundedBoxBrush(Fill, Radius, Edge, bActive ? 3.f : 1.5f))
			.SetHovered(FSlateRoundedBoxBrush(Fill, Radius, RGB(TEXT("EF8845")), 3.f))
			.SetPressed(FSlateRoundedBoxBrush(Fill * .85f, Radius, Ink, 3.f))
			.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0,2,0,0));
		Btn->SetStyle(Style);
		Btn->SetCursor(EMouseCursor::Hand);
		Btn->Bind(MoveTemp(Click));
		if (!Text.IsEmpty())
		{
			auto* Caption = Tree.ConstructWidget<UTextBlock>();
			Caption->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", Size));
			Caption->SetText(FText::FromString(Text));
			Caption->SetColorAndOpacity(Foreground);
			Caption->SetJustification(ETextJustify::Center);
			Caption->SetVisibility(ESlateVisibility::HitTestInvisible);
			Btn->SetContent(Caption);
		}
		return Btn;
	}

	USizeBox* Sized(UWidgetTree& Tree, UWidget* Content, float Height, float Width = 0)
	{
		auto* Box = Tree.ConstructWidget<USizeBox>();
		Box->SetHeightOverride(Height);
		if (Width > 0) { Box->SetWidthOverride(Width); }
		Box->SetContent(Content);
		return Box;
	}

	EMouseSlot DyeFor(EMouseSlot Part)
	{
		if (Part == EMouseSlot::Head || Part == EMouseSlot::Eyes || Part == EMouseSlot::Mouth)
		{
			return EMouseSlot::Body;
		}
		return Part;
	}
}

UMouseCrewButton::UMouseCrewButton()
{
	InitIsFocusable(false);
}

void UMouseCrewButton::Bind(TFunction<void()> Action)
{
	Click = MoveTemp(Action);
	OnClicked.AddUniqueDynamic(this, &ThisClass::Invoke);
}

void UMouseCrewButton::Invoke()
{
	if (Click) { Click(); }
}

void UMouseCrewCustomization::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);
	Stream.GenerateNewSeed();
	const auto* Player = CastChecked<AMouseMouseCharacter>(GetOwningPlayerPawn());
	Book = Player->Crew->Wardrobe;
	Draft = GetOwningPlayerState<AMouseCrewPlayerState>()->Appearance;
	Studio->SetLightIntensity(1.35f);
	Studio->SetSkyIntensity(.6f);
	Studio->SetBackgroundColor(RGB(TEXT("4DAFA1")));
	Studio->SetShowFlag(TEXT("EyeAdaptation"), false);
	Studio->SetShowFlag(TEXT("MotionBlur"), false);
	Studio->SetShowFlag(TEXT("Bloom"), false);
	Model = CastChecked<AMouseCrewPreview>(Studio->Spawn(AMouseCrewPreview::StaticClass()));
	Model->Crew->Wardrobe = Book;
	Model->SetActorEnableCollision(false);
	auto Light = [&](const FRotator& Angle, float Strength, FLinearColor Tint)
	{
		auto* Fill = NewObject<UDirectionalLightComponent>(Model);
		Fill->SetWorldRotation(Angle);
		Fill->SetIntensity(Strength);
		Fill->SetForwardShadingPriority(FMath::RoundToInt(Strength * 10));
		Fill->SetLightColor(Tint);
		Fill->SetCastShadows(false);
		Fill->RegisterComponent();
	};
	Light(FRotator(-24,-110,0), 2.f, FLinearColor(1,.94,.86));
	Light(FRotator(17,-52,0), .48f, FLinearColor(.81,.95,1));
	Light(FRotator(-34,58,0), 1.65f, FLinearColor(1,.9,.67));
	Shuffle->Bind([this]
	{
		if (!bSaving && Book->Randomize(Draft, Stream))
		{
			Notice->SetText(FText::FromString(TEXT("随机搭配完成，喜欢就保存吧！")));
			Update();
		}
	});
	ResetLook->Bind([this]
	{
		if (bSaving) { return; }
		if (Book->Presets.IsEmpty() || !Book->Accepts(Book->Presets[0])) { return; }
		Draft = Book->Presets[0];
		Distance = DefaultDistance;
		Yaw = -12;
		Notice->SetText(FText::FromString(TEXT("已预览默认外观")));
		Category = EMouseSlot::Head;
		DyeSlot = EMouseSlot::Body;
		Options->ScrollToStart();
		Update();
	});
	SaveLook->Bind([this]{ Submit(); });
	Cancel->Bind([this]{ Close(); });
	for (int32 I = 0; I < Book->Presets.Num(); ++I)
	{
		const auto& Sample = Book->Presets[I];
		const FMouseWear* Body = Book->Equipped(Sample, EMouseSlot::Body);
		if (!Body || !Book->Accepts(Sample)) { continue; }
		auto* Btn = Button(*WidgetTree, FString::FromInt(I+1), FLinearColor::FromSRGBColor(Body->Color), Ink,
			false, [this,I]
			{
				if (bSaving) { return; }
				Draft = Book->Presets[I];
				Notice->SetText(FText::FromString(TEXT("已套用搭配，可继续调整")));
				Update();
			}, 12, 16);
		Samples->AddChildToHorizontalBox(Sized(*WidgetTree, Btn, 44, 44))->SetPadding(FMargin(0,0,9,0));
	}
	Update();
}

void UMouseCrewCustomization::NativeDestruct()
{
	if (IsValid(Model)) { Model->Destroy(); }
	Model = nullptr;
	Book = nullptr;
	Super::NativeDestruct();
}

void UMouseCrewCustomization::SetCategory(EMouseSlot Type)
{
	if (bSaving) { return; }
	Category = Type;
	DyeSlot = DyeFor(Type);
	if (Type == EMouseSlot::Hat)
	{
		for (const auto& Part : Draft.Parts)
		{
			const auto EquippedSlot = Book->Find(Part.Id)->Slot;
			if (EquippedSlot >= EMouseSlot::Hat) { DyeSlot = EquippedSlot; break; }
		}
	}
	Options->ScrollToStart();
	Update(false);
}

void UMouseCrewCustomization::Choose(EMouseSlot Type, FName Id)
{
	if (bSaving) { return; }
	const auto Old = Draft;
	if (Book->Select(Draft, Type, Id))
	{
		DyeSlot = DyeFor(Type);
		TArray<FString> Removed;
		for (const FMouseWear& Part : Old.Parts)
		{
			const auto* Before = Book->Find(Part.Id);
			if (Before->Slot != Type && !Book->Equipped(Draft, Before->Slot))
			{
				Removed.Add(Before->Label.ToString());
			}
		}
		Notice->SetText(FText::FromString(Removed.IsEmpty() ? TEXT("仅预览，保存后队友可见") :
			FString(TEXT("搭配冲突，已取下")) + FString::Join(Removed, TEXT("、"))));
		Update();
	}
}

void UMouseCrewCustomization::Update(bool bDress)
{
	if (bDress)
	{
		Model->Crew->Dress(Draft);
		UpdateCamera();
	}
	Categories->ClearChildren();
	for (const auto& Section : Sections)
	{
		const bool Active = Category == Section.Type;
		auto* Btn = Button(*WidgetTree, Section.Title, Active ? Teal : Cream, Active ? Cream : Ink,
			Active, [this, Type=Section.Type]{ SetCategory(Type); });
		Categories->AddChildToVerticalBox(Sized(*WidgetTree, Btn, 43))->SetPadding(FMargin(0,0,0,6));
	}
	Caption->SetText(FText::FromString(Label(Category)));
	Options->ClearChildren();
	const auto AddRow = [&](EMouseSlot Type, FName Id, const FString& Title)
	{
		const auto* Worn = Book->Equipped(Draft, Type);
		const bool On = Worn ? Worn->Id == Id : Id.IsNone();
		auto* Btn = Button(*WidgetTree, Title + (On ? TEXT("    ●") : TEXT("")),
			On ? RGB(TEXT("FFCF42")) : RGB(TEXT("EDF3EB")), Ink, On,
			[this,Type,Id]{ Choose(Type, Id); });
		auto* Box = Sized(*WidgetTree, Btn, Category == EMouseSlot::Hat ? 45 : 66);
		CastChecked<UScrollBoxSlot>(Options->AddChild(Box))->SetPadding(FMargin(0,0,6,9));
	};
	if (Category == EMouseSlot::Hair || Category == EMouseSlot::Nose)
	{
		AddRow(Category, NAME_None, TEXT("不佩戴"));
	}
	for (const FMouseStyle& Style : Book->Styles)
	{
		if (Style.Slot == Category || (Category == EMouseSlot::Hat && Style.Slot >= EMouseSlot::Hat))
		{
			AddRow(Style.Slot, Style.Id, Style.Label.ToString());
		}
	}
	if (Category == EMouseSlot::Hat && DyeSlot >= EMouseSlot::Hat && Book->Equipped(Draft, DyeSlot))
	{
		AddRow(DyeSlot, NAME_None, TEXT("取下当前饰品"));
	}
	Colors->ClearChildren();
	if (!Book->Equipped(Draft, DyeSlot)) { DyeSlot = EMouseSlot::Body; }
	const auto* Worn = Book->Equipped(Draft, DyeSlot);
	DyeLabel->SetText(DyeSlot >= EMouseSlot::Hat ? Book->Find(Worn->Id)->Label : FText::FromString(Label(DyeSlot)));
	for (const FColor Color : Book->Palette())
	{
		const bool Active = Worn->Color == Color;
		const FLinearColor Fill = FLinearColor::FromSRGBColor(Color);
		auto* Btn = Button(*WidgetTree, Active ? TEXT("●") : TEXT(""), Fill,
			Fill.GetLuminance() > .35 ? Ink : Cream, Active, [this, Color]
			{
				if (!bSaving && Book->Dye(Draft, DyeSlot, Color))
				{
					Notice->SetText(FText::FromString(TEXT("仅预览，保存后队友可见")));
					Update();
				}
			}, 24, 13);
		Colors->AddChildToHorizontalBox(Sized(*WidgetTree, Btn, 43, 43))->SetPadding(FMargin(0,0,7,0));
	}
}

void UMouseCrewCustomization::Submit()
{
	auto* State = GetOwningPlayerState<AMouseCrewPlayerState>();
	if (!bSaving && State && !State->IsSaving() && Book->Accepts(Draft))
	{
		bSaving = true;
		Notice->SetText(FText::FromString(TEXT("正在保存…")));
		State->SubmitPersonalLook(Draft);
	}
}

void UMouseCrewCustomization::SaveFinished(bool bSuccess)
{
	bSaving = false;
	if (bSuccess) { Close(); }
	else { Notice->SetText(FText::FromString(TEXT("保存失败，原外观未变。请重试。"))); }
}

void UMouseCrewCustomization::Close()
{
	if (!bSaving)
	{
		if (auto* PC = Cast<AMouseMousePlayerController>(GetOwningPlayer())) { PC->CloseCrewEditor(); }
	}
}

void UMouseCrewCustomization::UpdateCamera()
{
	const float Aim = FMath::Lerp(106.f, 150.f, FMath::Clamp((DefaultDistance - Distance) / 110.f, 0.f, 1.f));
	const FVector Eye(0,Distance,Aim + 12);
	Studio->SetViewLocation(Eye);
	Studio->SetViewRotation((FVector(0,0,Aim) - Eye).Rotation());
	Model->SetActorRotation(FRotator(0,Yaw,0));
}

FReply UMouseCrewCustomization::NativeOnKeyDown(const FGeometry&, const FKeyEvent& Key)
{
	if (!Key.IsRepeat() && (Key.GetKey() == EKeys::C || Key.GetKey() == EKeys::Escape)) { Close(); }
	return FReply::Handled();
}

FReply UMouseCrewCustomization::NativeOnMouseButtonDown(const FGeometry&, const FPointerEvent& Mouse)
{
	if (Mouse.GetEffectingButton() == EKeys::LeftMouseButton &&
		Studio->GetCachedGeometry().IsUnderLocation(Mouse.GetScreenSpacePosition()))
	{
		bDragging = true;
		return FReply::Handled().CaptureMouse(TakeWidget());
	}
	return FReply::Handled();
}

FReply UMouseCrewCustomization::NativeOnMouseButtonUp(const FGeometry&, const FPointerEvent&)
{
	bDragging = false;
	return FReply::Handled().ReleaseMouseCapture();
}

void UMouseCrewCustomization::NativeOnMouseCaptureLost(const FCaptureLostEvent& Event)
{
	bDragging = false;
	Super::NativeOnMouseCaptureLost(Event);
}

FReply UMouseCrewCustomization::NativeOnMouseMove(const FGeometry&, const FPointerEvent& Mouse)
{
	if (bDragging)
	{
		Yaw = FMath::UnwindDegrees(Yaw + Mouse.GetCursorDelta().X * .58f);
		UpdateCamera();
	}
	return FReply::Handled();
}

FReply UMouseCrewCustomization::NativeOnMouseWheel(const FGeometry&, const FPointerEvent& Mouse)
{
	if (Studio->GetCachedGeometry().IsUnderLocation(Mouse.GetScreenSpacePosition()))
	{
		Distance = FMath::Clamp(Distance - Mouse.GetWheelDelta() * 10.f, 68.f, 246.f);
		UpdateCamera();
	}
	return FReply::Handled();
}
