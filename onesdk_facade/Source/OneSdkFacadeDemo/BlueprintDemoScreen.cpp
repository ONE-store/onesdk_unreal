// Copyright One store Co., Ltd.

#include "BlueprintDemoScreen.h"
#include "PurchaseExampleBase.h"
#include "SamplePurchaseSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/VerticalBox.h"

namespace
{
	const FLinearColor BlueprintGraphAccent(0.35f, 0.72f, 1.f);
	const FLinearColor BlueprintProductAccent(0.45f, 0.85f, 0.80f);

	const TCHAR* const BlueprintExampleClassPath = TEXT("/Game/Blueprints/BP_PurchaseExample.BP_PurchaseExample_C");

	const EOneSdkProductType DemoProductTypes[] = { EOneSdkProductType::InApp, EOneSdkProductType::Subs };
}

void UBlueprintDemoScreen::NativeConstruct()
{
	Super::NativeConstruct();

	UClass* ExampleClass = LoadClass<UPurchaseExampleBase>(nullptr, BlueprintExampleClassPath);
	if (!ExampleClass)
	{
		AddLog(TEXT("[Blueprint] BP_PurchaseExample not found (/Game/Blueprints/BP_PurchaseExample)."));
		return;
	}
	Example = NewObject<UPurchaseExampleBase>(this, ExampleClass);
	Example->OnProducts.AddUObject(this, &UBlueprintDemoScreen::AddProductButtons);

	// Show the products on entry - ONEsdk connects on the first request (Connect is optional)
	QueryProducts();
}

void UBlueprintDemoScreen::BuildContent(UVerticalBox* Content)
{
	UVerticalBox* Graph = AddSection(Content, TEXT("Blueprint 그래프 · BP_PurchaseExample"),
		TEXT("결제 흐름이 Blueprint 그래프에 있다(Content/Blueprints/BP_PurchaseExample). 버튼은 그래프의 이벤트를 부르기만 한다."),
		BlueprintGraphAccent);
	UUniformGridPanel* Grid = AddButtonGrid(Graph);

	AddGridButton(Grid, TEXT("연결 (Connect)"), [this]()
	{
		if (Example)
		{
			Example->ConnectStore();
		}
	});
	AddGridButton(Grid, TEXT("상품 조회 (Query Product Details)"), [this]() { QueryProducts(); });
	AddGridButton(Grid, TEXT("구매 조회 (Query Purchases)"), [this]()
	{
		if (Example)
		{
			for (EOneSdkProductType Type : DemoProductTypes)
			{
				Example->QueryOwnedPurchases(Type);
			}
		}
	});

	UVerticalBox* Products = AddSection(Content, TEXT("상품 · 누르면 구매"),
		TEXT("그래프의 Purchase → 지급 → 소모성은 Consume, 그 밖은 Acknowledge. 결과는 로그에 [Blueprint] 로 나온다."),
		BlueprintProductAccent);
	ProductList = WidgetTree->ConstructWidget<UVerticalBox>();
	Products->AddChildToVerticalBox(ProductList);
}

void UBlueprintDemoScreen::QueryProducts()
{
	const USamplePurchaseSubsystem* Purchases = USamplePurchaseSubsystem::Get(this);
	if (!Example || !Purchases)
	{
		return;
	}
	if (ProductList)
	{
		ProductList->ClearChildren();
	}

	// One product query per type - the product IDs to query come from the product table (DT_Products)
	for (EOneSdkProductType Type : DemoProductTypes)
	{
		const TArray<FString> ProductIds = Purchases->GetProductIds(Type);
		if (!ProductIds.IsEmpty())
		{
			Example->QueryProducts(ProductIds, Type);
		}
	}
}

void UBlueprintDemoScreen::AddProductButtons(const TArray<FOneSdkProductDetails>& Products)
{
	if (!ProductList)
	{
		return;
	}
	for (const FOneSdkProductDetails& Product : Products)
	{
		const FString Label = FString::Printf(TEXT("%s  %s"),
			Product.Title.IsEmpty() ? *Product.ProductId : *Product.Title, *Product.FormattedPrice);
		AddWideButton(ProductList, Label, [this, Product]()
		{
			if (Example)
			{
				Example->PurchaseProduct(Product);
			}
		});
	}
}
