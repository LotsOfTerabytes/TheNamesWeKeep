#pragma once

#include "CoreMinimal.h"

/**
 * The grey-box layout for L_ProofMercy, in centimetres. Original block-out, not traced from any map.
 *
 * Yard at the origin; the player starts south of it looking north (+Y). The reading room (8 m x 6 m, walls 3 m) is
 * centred at (0, 12 m) with the 86 cm (34 in) doorway in its south wall and two window openings in its east wall.
 * Three house shells stand east of it; the southern one is the store. Every span layer adds or replaces dressing
 * on that permanent base, so each state reads differently from the start.
 */
enum class ETNWKProofShape : uint8
{
    Cube,
    Cylinder,
    Sphere,
    Cone
};

struct FTNWKProofBox
{
    ETNWKProofShape Shape = ETNWKProofShape::Cube;
    FVector Center = FVector::ZeroVector;
    /** Full size in cm; engine basic shapes are 100 cm, so scale = Size / 100. */
    FVector Size = FVector(100.0);
    FRotator Rotation = FRotator::ZeroRotator;
    const TCHAR* Label = TEXT("Box");
};

struct FTNWKProofLayerDressing
{
    /** The span-layer name, which is also the Data Layer asset's name. */
    FName LayerName;
    FColor DebugColor = FColor::White;
    TArray<FTNWKProofBox> Boxes;
};

namespace TNWKProofMapLayout
{
    inline FTNWKProofBox Box(const TCHAR* Label, const FVector& Center, const FVector& Size,
        const FRotator& Rotation = FRotator::ZeroRotator, ETNWKProofShape Shape = ETNWKProofShape::Cube)
    {
        FTNWKProofBox Result;
        Result.Shape = Shape;
        Result.Center = Center;
        Result.Size = Size;
        Result.Rotation = Rotation;
        Result.Label = Label;
        return Result;
    }

    inline constexpr double HouseY[3] = { 0.0, 800.0, 1600.0 };
    inline constexpr double WindowY[2] = { 1050.0, 1350.0 };

    /** The permanent shells: reading-room walls around the doorway and window openings, and three houses. */
    inline TArray<FTNWKProofBox> BuildBase()
    {
        TArray<FTNWKProofBox> Boxes;
        // Reading room: north and west walls.
        Boxes.Add(Box(TEXT("ReadingRoom_NorthWall"), FVector(0, 1500, 150), FVector(820, 20, 300)));
        Boxes.Add(Box(TEXT("ReadingRoom_WestWall"), FVector(-400, 1200, 150), FVector(20, 600, 300)));
        // South wall with the 86 cm doorway (2.1 m high) at x = 0.
        Boxes.Add(Box(TEXT("ReadingRoom_SouthWall_W"), FVector(-226.5, 900, 150), FVector(367, 20, 300)));
        Boxes.Add(Box(TEXT("ReadingRoom_SouthWall_E"), FVector(226.5, 900, 150), FVector(367, 20, 300)));
        Boxes.Add(Box(TEXT("ReadingRoom_DoorHead"), FVector(0, 900, 255), FVector(86, 20, 90)));
        // East wall with two 1 m window openings, sill at 1 m.
        Boxes.Add(Box(TEXT("ReadingRoom_EastWall_S"), FVector(400, 950, 150), FVector(20, 100, 300)));
        Boxes.Add(Box(TEXT("ReadingRoom_EastWall_Mid"), FVector(400, 1200, 150), FVector(20, 200, 300)));
        Boxes.Add(Box(TEXT("ReadingRoom_EastWall_N"), FVector(400, 1450, 150), FVector(20, 100, 300)));
        for (const double Y : WindowY)
        {
            Boxes.Add(Box(TEXT("ReadingRoom_EastWall_Sill"), FVector(400, Y, 50), FVector(20, 100, 100)));
            Boxes.Add(Box(TEXT("ReadingRoom_EastWall_Lintel"), FVector(400, Y, 250), FVector(20, 100, 100)));
        }
        // House shells; the southern one is the store.
        Boxes.Add(Box(TEXT("Store"), FVector(1400, HouseY[0], 150), FVector(500, 500, 300)));
        Boxes.Add(Box(TEXT("House_A"), FVector(1400, HouseY[1], 150), FVector(500, 500, 300)));
        Boxes.Add(Box(TEXT("House_B"), FVector(1400, HouseY[2], 150), FVector(500, 500, 300)));
        return Boxes;
    }

    /** One entry per L_Mercy_* span layer in the architecture catalogue (section 2). */
    inline TArray<FTNWKProofLayerDressing> BuildLayerDressing()
    {
        TArray<FTNWKProofLayerDressing> Layers;
        auto Add = [&Layers](const TCHAR* Name, FColor Color) -> TArray<FTNWKProofBox>&
        {
            FTNWKProofLayerDressing& Layer = Layers.AddDefaulted_GetRef();
            Layer.LayerName = FName(Name);
            Layer.DebugColor = Color;
            return Layer.Boxes;
        };
        const ETNWKProofShape Cyl = ETNWKProofShape::Cylinder;

        {   // Open framing on the reading room, lumber stacks, sawhorses, the chalked press rectangle.
            TArray<FTNWKProofBox>& B = Add(TEXT("L_Mercy_Unfinished"), FColor(200, 150, 90));
            for (int32 K = 0; K < 5; ++K)
            {
                B.Add(Box(TEXT("Rafter"), FVector(0, 950 + 130 * K, 315), FVector(840, 15, 15)));
            }
            for (const double X : { -400.0, 400.0 })
            {
                for (const double Y : { 900.0, 1500.0 })
                {
                    B.Add(Box(TEXT("FramingPost"), FVector(X, Y, 350), FVector(15, 15, 100)));
                }
            }
            for (int32 Level = 0; Level < 3; ++Level)
            {
                B.Add(Box(TEXT("Lumber"), FVector(-800, 560, 5 + 10 * Level), FVector(400, 30, 10)));
                B.Add(Box(TEXT("Lumber"), FVector(-800, 640, 5 + 10 * Level), FVector(400, 30, 10)));
            }
            for (const double X : { -800.0, -500.0 })
            {
                B.Add(Box(TEXT("Sawhorse_Beam"), FVector(X, 300, 80), FVector(100, 10, 10)));
                B.Add(Box(TEXT("Sawhorse_Leg"), FVector(X - 45, 300, 40), FVector(10, 40, 80)));
                B.Add(Box(TEXT("Sawhorse_Leg"), FVector(X + 45, 300, 40), FVector(10, 40, 80)));
            }
            B.Add(Box(TEXT("ChalkedPressRectangle"), FVector(0, 1300, 0.5), FVector(150, 100, 1)));
        }
        {   // Installed press, type cases, notice wall.
            TArray<FTNWKProofBox>& B = Add(TEXT("L_Mercy_PressRoom"), FColor(60, 60, 70));
            B.Add(Box(TEXT("Press"), FVector(0, 1300, 75), FVector(150, 100, 150)));
            B.Add(Box(TEXT("TypeCase"), FVector(-250, 1420, 60), FVector(120, 50, 120)));
            B.Add(Box(TEXT("TypeCase"), FVector(250, 1420, 60), FVector(120, 50, 120)));
            B.Add(Box(TEXT("NoticeWall"), FVector(0, 1485, 170), FVector(300, 6, 160)));
        }
        {   // Shuttered and boarded openings: solid boards over both windows.
            TArray<FTNWKProofBox>& B = Add(TEXT("L_Mercy_OldWindows"), FColor(110, 80, 50));
            for (const double Y : WindowY)
            {
                B.Add(Box(TEXT("WindowBoards"), FVector(413, Y, 150), FVector(6, 116, 116)));
            }
        }
        {   // Glazed windows: open frames with a mullion, so the openings read as glass, not boards.
            TArray<FTNWKProofBox>& B = Add(TEXT("L_Mercy_NewWindows"), FColor(170, 210, 230));
            for (const double Y : WindowY)
            {
                B.Add(Box(TEXT("WindowFrame_Head"), FVector(400, Y, 205), FVector(24, 110, 10)));
                B.Add(Box(TEXT("WindowFrame_Sill"), FVector(400, Y, 95), FVector(24, 110, 10)));
                B.Add(Box(TEXT("WindowFrame_Jamb"), FVector(400, Y - 50, 150), FVector(24, 10, 110)));
                B.Add(Box(TEXT("WindowFrame_Jamb"), FVector(400, Y + 50, 150), FVector(24, 10, 110)));
                B.Add(Box(TEXT("WindowFrame_Mullion"), FVector(400, Y, 150), FVector(24, 4, 100)));
            }
        }
        {   // Mercy's slate on two legs in the yard.
            TArray<FTNWKProofBox>& B = Add(TEXT("L_Mercy_Slate"), FColor(40, 45, 50));
            B.Add(Box(TEXT("SlateBoard"), FVector(-700, 100, 150), FVector(200, 8, 120)));
            B.Add(Box(TEXT("SlateLeg"), FVector(-790, 100, 60), FVector(8, 8, 120), FRotator::ZeroRotator, Cyl));
            B.Add(Box(TEXT("SlateLeg"), FVector(-610, 100, 60), FVector(8, 8, 120), FRotator::ZeroRotator, Cyl));
        }
        {   // Folded empty sacks, the shuttered store with its notice.
            TArray<FTNWKProofBox>& B = Add(TEXT("L_Mercy_Scarcity"), FColor(180, 170, 120));
            for (int32 K = 0; K < 4; ++K)
            {
                B.Add(Box(TEXT("EmptySack"), FVector(-300 + 70 * K, 300, 4), FVector(60, 40, 8)));
            }
            B.Add(Box(TEXT("StoreShutter"), FVector(1145, HouseY[0], 120), FVector(6, 300, 200)));
            B.Add(Box(TEXT("StoreNotice"), FVector(1140, HouseY[0], 150), FVector(2, 60, 80)));
        }
        {   // Cots, the wash trough, Bea's peg (her empty place).
            TArray<FTNWKProofBox>& B = Add(TEXT("L_Mercy_Aftermath"), FColor(220, 220, 210));
            for (int32 K = 0; K < 4; ++K)
            {
                B.Add(Box(TEXT("Cot"), FVector(-500, 500 + 100 * K, 20), FVector(190, 70, 40)));
            }
            B.Add(Box(TEXT("WashTrough"), FVector(-850, 900, 25), FVector(200, 50, 50)));
            B.Add(Box(TEXT("Peg"), FVector(-200, 885, 170), FVector(5, 5, 25), FRotator(0, 0, 90), Cyl));
        }
        {   // Empty houses with open doors, left-behind piles in the yard.
            TArray<FTNWKProofBox>& B = Add(TEXT("L_Mercy_Evacuated"), FColor(150, 120, 100));
            for (const double Y : HouseY)
            {
                B.Add(Box(TEXT("OpenDoor"), FVector(1100, Y + 50, 105), FVector(100, 8, 210)));
            }
            B.Add(Box(TEXT("Pile"), FVector(-300, -200, 40), FVector(80, 80, 80), FRotator::ZeroRotator, ETNWKProofShape::Cone));
            B.Add(Box(TEXT("Pile"), FVector(0, -300, 40), FVector(80, 80, 80), FRotator::ZeroRotator, ETNWKProofShape::Cone));
            B.Add(Box(TEXT("Pile"), FVector(300, -200, 40), FVector(80, 80, 80), FRotator::ZeroRotator, ETNWKProofShape::Cone));
            B.Add(Box(TEXT("Bundle"), FVector(-150, -100, 30), FVector(60, 60, 60), FRotator::ZeroRotator, ETNWKProofShape::Sphere));
            B.Add(Box(TEXT("Bundle"), FVector(150, -100, 30), FVector(60, 60, 60), FRotator::ZeroRotator, ETNWKProofShape::Sphere));
        }
        {   // 1910, cooperative: the finished reading room (roofed) and the cooperative sign.
            TArray<FTNWKProofBox>& B = Add(TEXT("L_Mercy_1910_Coop"), FColor(90, 170, 110));
            B.Add(Box(TEXT("ReadingRoomRoof"), FVector(0, 1200, 320), FVector(840, 640, 20)));
            B.Add(Box(TEXT("SignPost"), FVector(-160, 800, 150), FVector(8, 8, 300), FRotator::ZeroRotator, Cyl));
            B.Add(Box(TEXT("SignPost"), FVector(160, 800, 150), FVector(8, 8, 300), FRotator::ZeroRotator, Cyl));
            B.Add(Box(TEXT("CooperativeSign"), FVector(0, 800, 270), FVector(340, 8, 70)));
        }
        {   // 1910, lease: patched roofs, half-painted fronts.
            TArray<FTNWKProofBox>& B = Add(TEXT("L_Mercy_1910_Lease"), FColor(200, 180, 80));
            for (const double Y : HouseY)
            {
                B.Add(Box(TEXT("RoofPatch"), FVector(1300, Y - 100, 305), FVector(150, 150, 10)));
                B.Add(Box(TEXT("RoofPatch"), FVector(1480, Y + 120, 305), FVector(120, 120, 10)));
                B.Add(Box(TEXT("HalfPaintedFront"), FVector(1146, Y, 75), FVector(4, 500, 150)));
            }
        }
        {   // 1910, lost: collapsed roof, fallen boards, ghost lettering through whitewash.
            TArray<FTNWKProofBox>& B = Add(TEXT("L_Mercy_1910_Lost"), FColor(120, 110, 105));
            B.Add(Box(TEXT("CollapsedRoof"), FVector(0, 1200, 170), FVector(840, 640, 20), FRotator(0, 0, 18)));
            B.Add(Box(TEXT("FallenBoard"), FVector(-300, 700, 10), FVector(300, 20, 20), FRotator(0, 30, 0)));
            B.Add(Box(TEXT("FallenBoard"), FVector(200, 650, 10), FVector(300, 20, 20), FRotator(0, -20, 0)));
            B.Add(Box(TEXT("FallenBoard"), FVector(1000, 400, 10), FVector(300, 20, 20), FRotator(0, 70, 0)));
            B.Add(Box(TEXT("GhostLettering"), FVector(1146, HouseY[1], 220), FVector(4, 300, 60)));
        }
        return Layers;
    }
}
