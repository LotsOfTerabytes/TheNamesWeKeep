#include "ProofMap/TNWKGreyMaterialsCommandlet.h"

#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace
{
    constexpr int32 Side = 512;

    uint32 Hash(int32 X, int32 Y, int32 Seed)
    {
        uint32 Value = static_cast<uint32>(X) * 374761393u + static_cast<uint32>(Y) * 668265263u + static_cast<uint32>(Seed) * 2246822519u;
        Value = (Value ^ (Value >> 13)) * 1274126177u;
        return Value ^ (Value >> 16);
    }

    /** Smooth value noise that repeats every CellsX by CellsY, so the map tiles. U and V are 0 to 1. */
    float Smooth(float U, float V, int32 CellsX, int32 CellsY, int32 Seed)
    {
        const float X = U * CellsX;
        const float Y = V * CellsY;
        const int32 X0 = FMath::FloorToInt32(X);
        const int32 Y0 = FMath::FloorToInt32(Y);
        const auto At = [&](int32 I, int32 J) { return static_cast<float>(Hash((I % CellsX + CellsX) % CellsX, (J % CellsY + CellsY) % CellsY, Seed) & 0xFFFF) / 65535.0f; };
        const float FX = FMath::SmoothStep(0.0f, 1.0f, X - X0);
        const float FY = FMath::SmoothStep(0.0f, 1.0f, Y - Y0);
        return FMath::Lerp(FMath::Lerp(At(X0, Y0), At(X0 + 1, Y0), FX), FMath::Lerp(At(X0, Y0 + 1), At(X0 + 1, Y0 + 1), FX), FY);
    }

    float Earth(float U, float V)
    {
        const float Patches = 0.45f * Smooth(U, V, 5, 5, 1) + 0.30f * Smooth(U, V, 13, 13, 2) + 0.25f * Smooth(U, V, 37, 37, 3);
        const float Grit = Smooth(U, V, 170, 170, 4);
        return Patches * 0.8f + 0.1f + (Grit > 0.82f ? 0.22f : Grit < 0.14f ? -0.22f : 0.0f);
    }

    float Boards(float U, float V)
    {
        constexpr int32 Count = 6;
        const int32 Board = FMath::Clamp(FMath::FloorToInt32(V * Count), 0, Count - 1);
        const float Across = V * Count - Board;
        const float Tone = 0.42f + 0.22f * (static_cast<float>(Hash(Board, 0, 9) & 0xFF) / 255.0f);
        const float Streaks = 0.55f * Smooth(U, V, 5, 90, 20 + Board) + 0.45f * Smooth(U, V, 11, 230, 40 + Board);
        const float Edge = FMath::Min(Across, 1.0f - Across);
        const float Gap = Edge < 0.035f ? 0.0f : Edge < 0.08f ? 0.75f : 1.0f;
        return (Tone + 0.36f * (Streaks - 0.5f)) * Gap;
    }

    template <typename AssetType>
    AssetType* Fresh(const TCHAR* Name, UPackage*& OutPackage)
    {
        const FString Path = FString::Printf(TEXT("/Game/Maps/Proof/%s"), Name);
        OutPackage = CreatePackage(*Path);
        if (FPackageName::DoesPackageExist(Path)) { OutPackage->FullyLoad(); }
        if (AssetType* Existing = FindObject<AssetType>(OutPackage, Name)) { return Existing; }
        return NewObject<AssetType>(OutPackage, Name, RF_Public | RF_Standalone);
    }

    bool Save(UPackage* Package, UObject* Asset)
    {
        Package->MarkPackageDirty();
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
        const bool bSaved = UPackage::SavePackage(Package, Asset, *File, Args);
        UE_LOG(LogTemp, Display, TEXT("%s %s"), bSaved ? TEXT("Saved") : TEXT("Could not save"), *File);
        return bSaved;
    }

    UTexture2D* MakeMap(const TCHAR* Name, float (*Shade)(float, float))
    {
        // What is already made and committed is left alone: delete an asset to have it made again.
        const FString Path = FString::Printf(TEXT("/Game/Maps/Proof/%s"), Name);
        if (FPackageName::DoesPackageExist(Path)) { return LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("%s.%s"), *Path, Name)); }
        UPackage* Package = nullptr;
        UTexture2D* Texture = Fresh<UTexture2D>(Name, Package);
        TArray<uint8> Pixels;
        Pixels.SetNumUninitialized(Side * Side);
        for (int32 Y = 0; Y < Side; ++Y)
        {
            for (int32 X = 0; X < Side; ++X)
            {
                Pixels[Y * Side + X] = static_cast<uint8>(FMath::Clamp(Shade((X + 0.5f) / Side, (Y + 0.5f) / Side), 0.0f, 1.0f) * 255.0f);
            }
        }
        Texture->PreEditChange(nullptr);
        Texture->Source.Init(Side, Side, 1, 1, TSF_G8, Pixels.GetData());
        Texture->SRGB = false;
        Texture->CompressionSettings = TC_Grayscale;
        Texture->MipGenSettings = TMGS_SimpleAverage;
        Texture->PostEditChange();
        return Save(Package, Texture) ? Texture : nullptr;
    }

    template <typename ExpressionType>
    ExpressionType* Node(UMaterial* Material)
    {
        ExpressionType* Expression = NewObject<ExpressionType>(Material);
        Material->GetExpressionCollection().AddExpression(Expression);
        return Expression;
    }

    UMaterialExpressionScalarParameter* Scalar(UMaterial* Material, const TCHAR* Name, float Value)
    {
        UMaterialExpressionScalarParameter* Expression = Node<UMaterialExpressionScalarParameter>(Material);
        Expression->ParameterName = Name;
        Expression->DefaultValue = Value;
        return Expression;
    }

}

static bool MakeGrain(const TCHAR* Name, UTexture2D* EarthMap, bool bPainted);

int32 UTNWKGreyMaterialsCommandlet::Main(const FString& Params)
{
    UTexture2D* EarthMap = MakeMap(TEXT("TEMP_T_Earth"), &Earth);
    UTexture2D* BoardMap = MakeMap(TEXT("TEMP_T_Boards"), &Boards);
    if (!EarthMap || !BoardMap) { return 1; }
    // One colour a thing, and ground painted by its vertices.
    return MakeGrain(TEXT("TEMP_M_Grain"), EarthMap, false) && MakeGrain(TEXT("TEMP_M_Painted"), EarthMap, true) ? 0 : 1;
}

static bool MakeGrain(const TCHAR* Name, UTexture2D* EarthMap, bool bPainted)
{
    if (FPackageName::DoesPackageExist(FString::Printf(TEXT("/Game/Maps/Proof/%s"), Name))) { return true; }
    UPackage* Package = nullptr;
    UMaterial* Material = Fresh<UMaterial>(Name, Package);
    Material->PreEditChange(nullptr);
    Material->GetExpressionCollection().Empty();

    UMaterialExpressionTextureObjectParameter* Map = Node<UMaterialExpressionTextureObjectParameter>(Material);
    Map->ParameterName = TEXT("GrainMap");
    Map->Texture = EarthMap;
    Map->SamplerType = SAMPLERTYPE_LinearGrayscale;

    UMaterialExpressionCustom* Grain = Node<UMaterialExpressionCustom>(Material);
    Grain->OutputType = CMOT_Float1;
    Grain->Description = TEXT("Grain");
    Grain->Inputs.Reset();
    const auto Feed = [Grain](const TCHAR* Name, UMaterialExpression* From)
    {
        FCustomInput& Input = Grain->Inputs.AddDefaulted_GetRef();
        Input.InputName = Name;
        Input.Input.Expression = From;
    };
    Feed(TEXT("Map"), Map);
    Feed(TEXT("UV"), Node<UMaterialExpressionTextureCoordinate>(Material));
    Feed(TEXT("Tile"), Scalar(Material, TEXT("Tile"), 900.0f));
    Feed(TEXT("MeshUV"), Scalar(Material, TEXT("MeshUV"), 0.0f));
    Feed(TEXT("Amount"), Scalar(Material, TEXT("Grain"), 0.0f));
    // World-aligned on whichever axis the face looks along, at two scales so the repeat does not show.
    Grain->Code = TEXT(
        "float3 P = WSDemote(GetWorldPosition(Parameters));\n"
        "float3 A = abs(Parameters.TangentToWorld[2]);\n"
        "float2 W = A.z > 0.6 ? P.xy : (A.x > A.y ? P.yz : P.xz);\n"
        "float2 At = lerp(W / Tile, UV, MeshUV);\n"
        "float Fine = Texture2DSample(Map, MapSampler, At).r;\n"
        "float Broad = Texture2DSample(Map, MapSampler, At * 0.137 + 0.31).r;\n"
        "float G = lerp(Fine * 0.72 + Broad * 0.28, Fine, MeshUV);\n"
        "return 1.0 + Amount * (G * 2.0 - 1.0);");

    UMaterialExpressionVectorParameter* Colour = Node<UMaterialExpressionVectorParameter>(Material);
    Colour->ParameterName = TEXT("Color");
    Colour->DefaultValue = FLinearColor(0.3f, 0.3f, 0.3f);
    UMaterialExpression* Paint = Colour;
    if (bPainted) { Paint = Node<UMaterialExpressionVertexColor>(Material); }
    UMaterialExpressionMultiply* Tinted = Node<UMaterialExpressionMultiply>(Material);
    Tinted->A.Expression = Paint;
    Tinted->B.Expression = Grain;
    UMaterialExpressionMultiply* Lit = Node<UMaterialExpressionMultiply>(Material);
    Lit->A.Expression = Colour;
    Lit->B.Expression = Scalar(Material, TEXT("Glow"), 0.0f);
    UMaterialExpressionConstant* Rough = Node<UMaterialExpressionConstant>(Material);
    Rough->R = 0.88f;
    UMaterialExpressionConstant* Specular = Node<UMaterialExpressionConstant>(Material);
    Specular->R = 0.25f;

    UMaterialEditorOnlyData* Outputs = Material->GetEditorOnlyData();
    Outputs->BaseColor.Expression = Tinted;
    Outputs->EmissiveColor.Expression = Lit;
    Outputs->Roughness.Expression = Rough;
    Outputs->Specular.Expression = Specular;
    Material->bUsedWithInstancedStaticMeshes = true;
    Material->PostEditChange();
    return Save(Package, Material);
}
