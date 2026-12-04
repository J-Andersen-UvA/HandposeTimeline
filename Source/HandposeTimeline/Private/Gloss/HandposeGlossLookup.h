#pragma once

#include "CoreMinimal.h"
#include "HttpFwd.h"

class FHandposeGlossLookup
{
public:
    ~FHandposeGlossLookup();

    void lookup(const FString& animationName, TFunction<void(FString)> onComplete);
    void cancel();

private:
    FHttpRequestPtr request;
};
