#include "Gloss/HandposeGlossLookup.h"

#include "GenericPlatform/GenericPlatformHttp.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"

FHandposeGlossLookup::~FHandposeGlossLookup()
{
    cancel();
}

void FHandposeGlossLookup::lookup(
    const FString& animationName,
    TFunction<void(FString)> onComplete)
{
    cancel();
    const FHttpRequestRef newRequest = FHttpModule::Get().CreateRequest();
    request = newRequest;
    const FString filename = animationName + TEXT(".fbx");
    newRequest->SetURL(
        TEXT("https://signcollect.nl/animMIDI/public/index.php?requestName=") +
        FGenericPlatformHttp::UrlEncode(filename));
    newRequest->SetVerb(TEXT("GET"));
    newRequest->SetHeader(TEXT("Accept"), TEXT("text/plain"));
    newRequest->SetTimeout(8.0f);
    newRequest->SetDelegateThreadPolicy(EHttpRequestDelegateThreadPolicy::CompleteOnGameThread);
    newRequest->OnProcessRequestComplete().BindLambda(
        [this, onComplete](FHttpRequestPtr completed, FHttpResponsePtr response, bool connected)
        {
            if (request != completed)
            {
                return;
            }
            request.Reset();
            const bool hasGloss = connected && response.IsValid() &&
                EHttpResponseCodes::IsOk(response->GetResponseCode()) &&
                response->GetContentType().StartsWith(TEXT("text/plain"), ESearchCase::IgnoreCase);
            onComplete(hasGloss ? response->GetContentAsString().TrimStartAndEnd() : FString());
        });

    if (!newRequest->ProcessRequest() && request == newRequest)
    {
        cancel();
        onComplete(FString());
    }
}

void FHandposeGlossLookup::cancel()
{
    if (request.IsValid())
    {
        request->OnProcessRequestComplete().Unbind();
        request->CancelRequest();
        request.Reset();
    }
}
