// Copyright One store Co., Ltd.

#include "IONEstoreCommerceExtensions.h"
#include "Features/IModularFeatures.h"

IONEstoreCommerceExtensions* IONEstoreCommerceExtensions::Get()
{
	IModularFeatures& ModularFeatures = IModularFeatures::Get();
	const FName FeatureName = GetModularFeatureName();
	if (ModularFeatures.IsModularFeatureAvailable(FeatureName))
	{
		return &ModularFeatures.GetModularFeature<IONEstoreCommerceExtensions>(FeatureName);
	}
	return nullptr;
}
