// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).

#include "WorldState/StoryCondition.h"

bool FTNWKConditionTree::IsWellFormed(FString* OutError) const
{
	for (int32 Index = 0; Index < Nodes.Num(); ++Index)
	{
		const FTNWKConditionNode& Node = Nodes[Index];
		const bool bComposite = Node.Op == ETNWKConditionOp::All || Node.Op == ETNWKConditionOp::Any || Node.Op == ETNWKConditionOp::Not;
		if (!bComposite && Node.Children.Num() > 0)
		{
			if (OutError) { *OutError = FString::Printf(TEXT("node %d: only all, any and not have children"), Index); }
			return false;
		}
		if (Node.Op == ETNWKConditionOp::Not && Node.Children.Num() != 1)
		{
			if (OutError) { *OutError = FString::Printf(TEXT("node %d: not takes exactly one condition"), Index); }
			return false;
		}
		if ((Node.Op == ETNWKConditionOp::All || Node.Op == ETNWKConditionOp::Any) && Node.Children.Num() == 0)
		{
			if (OutError) { *OutError = FString::Printf(TEXT("node %d: all and any need at least one condition"), Index); }
			return false;
		}
		for (int32 Child : Node.Children)
		{
			// Children always follow their parent, so evaluation can never loop.
			if (Child <= Index || Child >= Nodes.Num())
			{
				if (OutError) { *OutError = FString::Printf(TEXT("node %d: child index %d out of order or range"), Index, Child); }
				return false;
			}
		}
	}
	return true;
}
