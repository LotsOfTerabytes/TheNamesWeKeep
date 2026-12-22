// Words on paper. WRITERS: every line in this file marked by its LOCTEXT key prefix Log, Errand, Person or Fund is a NEW LINE,
// cut down from docs/STORY_BIBLE.md, docs/MAP_DESIGN.html, docs/VISUAL_REQUIREMENTS.html and the mission objectives in
// world-state/data/missions.json. None adds a story fact, and none depends on a choice. Amos writes few words and leaves
// out what he is hiding; Nell writes whole sentences.

#include "Paper/TNWKNotebook.h"

#define LOCTEXT_NAMESPACE "TNWKNotebook"

const TArray<FTNWKMissionNote>& FTNWKNotebook::AllMissions()
{
    static const TArray<FTNWKMissionNote> Notes = []()
    {
        TArray<FTNWKMissionNote> Out;
        Out.Reserve(56);
        const auto Add = [&Out](const TCHAR* Id, const FText& Title, const FText& Errand, const TCHAR* Place, const FText& Log)
        {
            Out.Add({ FName(Id), Title, Errand, FName(Place), Log });
        };
        // Required missions, in the bible's order. FundBook's keepers depend on this order.
        Add(TEXT("P01"), LOCTEXT("TitleP01", "A Table for Seven"), LOCTEXT("ErrandP01", "The table, and the reading-room door."), TEXT("mercy"),
            LOCTEXT("LogP01", "Took the door off to get the table in. Card under the short leg. Promised Nell a day for the press."));
        Add(TEXT("P02"), LOCTEXT("TitleP02", "Return Address"), LOCTEXT("ErrandP02", "Mail and supplies, with Rosa."), TEXT("riggs_station"),
            LOCTEXT("LogP02", "Riggs with Rosa. Men on the road. Mail had a notice from Meridian."));
        Add(TEXT("C1_01"), LOCTEXT("TitleC1_01", "Other Men's Wages"), LOCTEXT("ErrandC1_01", "Bea has a plan. Hear it."), TEXT("dry_pass"),
            LOCTEXT("LogC1_01", "Company coach, at the dry pass. Some of what it carried was wages."));
        Add(TEXT("C1_02"), LOCTEXT("TitleC1_02", "The Price Cottage"), LOCTEXT("ErrandC1_02", "Move the Prices."), TEXT("price_cottage"),
            LOCTEXT("LogC1_02", "Moved the Prices to the cottage by Riggs. Nathan has railway work."));
        Add(TEXT("C1_03"), LOCTEXT("TitleC1_03", "A Receipt Is Not a Deed"), LOCTEXT("ErrandC1_03", "Blackwater, with Bea's receipt."), TEXT("riggs_station"),
            LOCTEXT("LogC1_03", "Blackwater. Pike says the receipt is not a deed. Dane had questions."));
        Add(TEXT("C1_04"), LOCTEXT("TitleC1_04", "The Work We Promised"), LOCTEXT("ErrandC1_04", "The press. Nell is waiting."), TEXT("mercy"),
            LOCTEXT("LogC1_04", "Found the press parts. Cleaned type. It printed."));
        Add(TEXT("C1_05"), LOCTEXT("TitleC1_05", "A Polite Eviction"), LOCTEXT("ErrandC1_05", "Company riding in."), TEXT("mercy"),
            LOCTEXT("LogC1_05", "Harker came with an offer. Bea got us some time."));
        Add(TEXT("C2_01"), LOCTEXT("TitleC2_01", "Names in the Margin"), LOCTEXT("ErrandC2_01", "Go with Nell to the old workers' houses."), TEXT("cinder_row"),
            LOCTEXT("LogC2_01", "Cinder Row with Nell. Met Bertha Kells."));
        Add(TEXT("C2_02"), LOCTEXT("TitleC2_02", "Paid in Full"), LOCTEXT("ErrandC2_02", "The Lindqvists' stove and tools."), TEXT("lindqvist_claim"),
            LOCTEXT("LogC2_02", "Took the Lindqvists what was theirs. They asked me to go."));
        Add(TEXT("C2_03"), LOCTEXT("TitleC2_03", "A Borrowed Sunday"), LOCTEXT("ErrandC2_03", "Sunday. Fishing."), TEXT("sunday_pool"),
            LOCTEXT("LogC2_03", "Sunday. Fished. Lived through the cooking. The Prices came to supper."));
        Add(TEXT("C2_04"), LOCTEXT("TitleC2_04", "The Clerk's Copy"), LOCTEXT("ErrandC2_04", "Nell's clerk, at Strawberry."), TEXT("strawberry"),
            LOCTEXT("LogC2_04", "Found the clerk. Nell has the copies. The roster too."));
        Add(TEXT("C2_05"), LOCTEXT("TitleC2_05", "The Name He Signed"), LOCTEXT("ErrandC2_05", "Nell is at the table."), TEXT("mercy"),
            LOCTEXT("LogC2_05", "Nell knows."));
        Add(TEXT("C3_01"), LOCTEXT("TitleC3_01", "Her Own Horse"), LOCTEXT("ErrandC3_01", "Ride out with Rosa to the interview."), TEXT("riggs_station"),
            LOCTEXT("LogC3_01", "Rode out with Rosa and took down a survivor's account. Sorted what is ready to print from what still needs a second source."));
        Add(TEXT("C3_02"), LOCTEXT("TitleC3_02", "The Vote"), LOCTEXT("ErrandC3_02", "Bea has called a meeting."), TEXT("mercy"),
            LOCTEXT("LogC3_02", "Counted hands. Nobody has to stay in the crew."));
        Add(TEXT("C3_03"), LOCTEXT("TitleC3_03", "Westbound Freight"), LOCTEXT("ErrandC3_03", "Take the Haddons west."), TEXT("mercy"),
            LOCTEXT("LogC3_03", "Took the Haddons west. Thieves on the road. Lark Siding is small and flat, by the rail."));
        Add(TEXT("C3_04"), LOCTEXT("TitleC3_04", "A Case With Two Names"), LOCTEXT("ErrandC3_04", "Pike, at Blackwater."), TEXT("riggs_station"),
            LOCTEXT("LogC3_04", "Pike speaks for Mercy. I have my own counsel. Ada Duarte's name goes first."));
        Add(TEXT("C3_05"), LOCTEXT("TitleC3_05", "A House With Windows"), LOCTEXT("ErrandC3_05", "Windows for the reading room."), TEXT("mercy"),
            LOCTEXT("LogC3_05", "Windows are in. Measured for Nell's office table. Measure the doorway first."));
        Add(TEXT("C4_01"), LOCTEXT("TitleC4_01", "Money Already Owed"), LOCTEXT("ErrandC4_01", "See what Meridian has shut."), TEXT("riggs_station"),
            LOCTEXT("LogC4_01", "Company store is shut. Wages held. Nathan has a payroll schedule. Bea has decided."));
        Add(TEXT("C4_02"), LOCTEXT("TitleC4_02", "Signals and Switches"), LOCTEXT("ErrandC4_02", "Scout the line."), TEXT("riggs_junction"),
            LOCTEXT("LogC4_02", "Walked the line. Got the signal gear. Planned the workers' way out."));
        Add(TEXT("C4_03"), LOCTEXT("TitleC4_03", "The Last Payroll"), LOCTEXT("ErrandC4_03", "The payroll train."), TEXT("sixmile_cut"),
            LOCTEXT("LogC4_03", "Bea is dead."));
        Add(TEXT("C4_04"), LOCTEXT("TitleC4_04", "What Came Back"), LOCTEXT("ErrandC4_04", "Bring them home."), TEXT("mercy"),
            LOCTEXT("LogC4_04", "Brought them home. Washed what we borrowed. First meeting without Bea."));
        Add(TEXT("C4_05"), LOCTEXT("TitleC4_05", "One Copy Goes East"), LOCTEXT("ErrandC4_05", "Help Nell print the names."), TEXT("mercy"),
            LOCTEXT("LogC4_05", "Helped Nell print the names. Mine is there."));
        Add(TEXT("C5_01"), LOCTEXT("TitleC5_01", "The Road Rosa Kept"), LOCTEXT("ErrandC5_01", "See what Rosa has ready."), TEXT("hollow_pass"),
            LOCTEXT("LogC5_01", "Rosa kept a road open. Rode some of it. Came back."));
        Add(TEXT("C5_02"), LOCTEXT("TitleC5_02", "People Before Furniture"), LOCTEXT("ErrandC5_02", "A seat for everyone."), TEXT("lark_siding"),
            LOCTEXT("LogC5_02", "First snow. A seat for everyone. Wagons to Lark Siding."));
        Add(TEXT("C5_03"), LOCTEXT("TitleC5_03", "In Someone Else's Custody"), LOCTEXT("ErrandC5_03", "Dane, at Riggs."), TEXT("riggs_station"),
            LOCTEXT("LogC5_03", "Dane has the papers. Told him where I will be."));
        Add(TEXT("C5_04"), LOCTEXT("TitleC5_04", "The Doors at Black Creek"), LOCTEXT("ErrandC5_04", "The archive."), TEXT("black_creek_archive"),
            LOCTEXT("LogC5_04", "Lifted the bar."));
        Add(TEXT("C5_05"), LOCTEXT("TitleC5_05", "A Horse That Is Ready"), LOCTEXT("ErrandC5_05", "Walk to Dane."), TEXT("black_creek_archive"),
            LOCTEXT("LogC5_05", "Walked to Dane."));
        Add(TEXT("C6_01"), LOCTEXT("TitleC6_01", "Put My Name There"), LOCTEXT("ErrandC6_01", "Testify."), TEXT(""),
            LOCTEXT("LogC6_01", "Took the oath. The door is in the record."));
        Add(TEXT("C6_02"), LOCTEXT("TitleC6_02", "The Price of a Place"), LOCTEXT("ErrandC6_02", "The receiver's office."), TEXT(""),
            LOCTEXT("LogC6_02", "Met the receiver with Pike. Struck out the clause that left out the dead."));
        Add(TEXT("C6_03"), LOCTEXT("TitleC6_03", "A Sentence Is Not an Answer"), LOCTEXT("ErrandC6_03", "The sentence."), TEXT(""),
            LOCTEXT("LogC6_03", "Heard the sentence. Bertha was outside."));
        Add(TEXT("C6_04"), LOCTEXT("TitleC6_04", "The Things He Can Give Back"), LOCTEXT("ErrandC6_04", "Write down what goes back, and to whom."), TEXT(""),
            LOCTEXT("LogC6_04", "Wrote down what goes back, and to whom. Rosa came. Wrote the letter."));
        Add(TEXT("C6_05"), LOCTEXT("TitleC6_05", "There Is Still a Train"), LOCTEXT("ErrandC6_05", "Nell is visiting."), TEXT(""),
            LOCTEXT("LogC6_05", "Nell came."));
        Add(TEXT("E01"), LOCTEXT("TitleE01", "Seven Years of Mail"), LOCTEXT("ErrandE01", "Ride in with the freight and the post."), TEXT("mercy"),
            LOCTEXT("LogE01", "Rode in with Rosa's freight and took the post round."));
        Add(TEXT("E02"), LOCTEXT("TitleE02", "The Whole Account"), LOCTEXT("ErrandE02", "Finish the interviews."), TEXT("cinder_row"),
            LOCTEXT("LogE02", "The account is set. Bertha said one passage gave him too much room. She was right; I cut it."));
        Add(TEXT("E03"), LOCTEXT("TitleE03", "No Errand for the Dead"), LOCTEXT("ErrandE03", "Hear Silas out."), TEXT(""),
            LOCTEXT("LogE03", "Silas brought a name. I sent what he had to the claimants, who can use it."));
        Add(TEXT("E04"), LOCTEXT("TitleE04", "A Table for Everyone"), LOCTEXT("ErrandE04", "The old table, and the doorway."), TEXT("mercy"),
            LOCTEXT("LogE04", "Took the door off. Supper."));

        // Companion stories.
        const FText Rosa = LOCTEXT("TitleRosa", "Rosa's tariff book");
        Add(TEXT("A_ROSA_1"), Rosa, LOCTEXT("ErrandRosa1", "Build Rosa a real freight route."), TEXT("riggs_station"), LOCTEXT("LogRosa1", "Rosa's route works, on paper and on the road."));
        Add(TEXT("A_ROSA_2"), Rosa, LOCTEXT("ErrandRosa2", "Rosa's contract. Don't shoot the customer."), TEXT("riggs_station"), LOCTEXT("LogRosa2", "Rosa has her contract. Nobody shot."));
        const FText Price = LOCTEXT("TitlePrice", "The Price house");
        Add(TEXT("A_PRICE_1"), Price, LOCTEXT("ErrandPrice1", "Help June look at land."), TEXT("price_cottage"), LOCTEXT("LogPrice1", "June found a plot they can pay for."));
        Add(TEXT("A_PRICE_2"), Price, LOCTEXT("ErrandPrice2", "Nathan's plan needs to be smaller."), TEXT("price_cottage"), LOCTEXT("LogPrice2", "Nathan's plan fits the plot now."));
        const FText Recipe = LOCTEXT("TitleTom", "Tom's bad recipe");
        Add(TEXT("A_TOM_1"), Recipe, LOCTEXT("ErrandTom1", "Find someone who knew Tom's old work."), TEXT("riggs_station"), LOCTEXT("LogTom1", "Found someone who remembers Tom's cooking."));
        Add(TEXT("A_TOM_2"), Recipe, LOCTEXT("ErrandTom2", "Tom's recipe. He won't say he lost it."), TEXT("mercy"), LOCTEXT("LogTom2", "Ate well. Tom's cooking. Wrote down the day."));
        const FText Letters = LOCTEXT("TitleSilas", "Silas's letters");
        Add(TEXT("A_SILAS_1"), Letters, LOCTEXT("ErrandSilas1", "Read Silas his sister's letters."), TEXT("riggs_station"), LOCTEXT("LogSilas1", "Read Silas his sister's letters."));
        Add(TEXT("A_SILAS_2"), Letters, LOCTEXT("ErrandSilas2", "Help Silas write back."), TEXT("mercy"), LOCTEXT("LogSilas2", "Silas wrote back."));
        const FText Laundry = LOCTEXT("TitleBertha", "Bertha's laundry");
        Add(TEXT("A_BERTHA_1"), Laundry, LOCTEXT("ErrandBertha1", "Write up what Bertha is owed."), TEXT("cinder_row"), LOCTEXT("LogBertha1", "Wrote up what Bertha is owed."));
        Add(TEXT("A_BERTHA_2"), Laundry, LOCTEXT("ErrandBertha2", "Mend Bertha's equipment. Pay the claim."), TEXT("cinder_row"), LOCTEXT("LogBertha2", "Mended the laundry. Paid the claim."));
        const FText Subscriptions = LOCTEXT("TitleSubs", "Nell's subscriptions");
        Add(TEXT("A_SUBS_1"), Subscriptions, LOCTEXT("ErrandSubs1", "Collect stories for Nell's paper."), TEXT("mercy"), LOCTEXT("LogSubs1", "Collected stories for a paper there isn't yet."));
        Add(TEXT("A_SUBS_2"), Subscriptions, LOCTEXT("ErrandSubs2", "Sign up Nell's subscribers."), TEXT("riggs_station"), LOCTEXT("LogSubs2", "Nell has subscribers. Paying."));
        const FText Guard = LOCTEXT("TitleGuard", "The other side of the robbery");
        Add(TEXT("A_GUARD_1"), Guard, LOCTEXT("ErrandGuard1", "Find the guard we hurt."), TEXT("riggs_station"), LOCTEXT("LogGuard1", "Found the guard we hurt."));
        Add(TEXT("A_GUARD_2"), Guard, LOCTEXT("ErrandGuard2", "Do what the guard asked."), TEXT("riggs_station"), LOCTEXT("LogGuard2", "Did what the guard asked for. No more than that."));
        const FText Graves = LOCTEXT("TitleGraves", "The missing headstones");
        Add(TEXT("A_GRAVES_1"), Graves, LOCTEXT("ErrandGraves1", "Match the graves to the records."), TEXT("black_creek_ruins"), LOCTEXT("LogGraves1", "Matched graves to the records."));
        Add(TEXT("A_GRAVES_2"), Graves, LOCTEXT("ErrandGraves2", "Ask the families about the names."), TEXT("black_creek_ruins"), LOCTEXT("LogGraves2", "The families confirmed the names."));
        return Out;
    }();
    return Notes;
}

const FTNWKMissionNote* FTNWKNotebook::FindMission(FName Mission)
{
    return Mission.IsNone() ? nullptr : AllMissions().FindByPredicate([Mission](const FTNWKMissionNote& Each) { return Each.Id == Mission; });
}

FText FTNWKFundBook::Describe(FName Kind)
{
    // world-state/data/tracks.json, fund.kinds.
    if (Kind == FName(TEXT("wages_kept"))) { return LOCTEXT("FundWages", "From the coach"); }
    if (Kind == FName(TEXT("subscriptions"))) { return LOCTEXT("FundSubscriptions", "Subscriptions"); }
    if (Kind == FName(TEXT("transport_contract"))) { return LOCTEXT("FundTransport", "Freight contract"); }
    if (Kind == FName(TEXT("restitution_cost"))) { return LOCTEXT("FundRestitution", "Paid back"); }
    if (Kind == FName(TEXT("contribution_returned"))) { return LOCTEXT("FundContribution", "Contribution returned"); }
    if (Kind == FName(TEXT("supplies"))) { return LOCTEXT("FundSupplies", "Supplies"); }
    if (Kind == FName(TEXT("compensation"))) { return LOCTEXT("FundCompensation", "Compensation"); }
    return LOCTEXT("FundOther", "Sundry");
}

FText FTNWKFundBook::KeeperTitle(ETNWKHand Keeper)
{
    switch (Keeper)
    {
    case ETNWKHand::Tom: return LOCTEXT("FundTom", "Fund book, kept by Tom");
    case ETNWKHand::Nell: return LOCTEXT("FundNell", "Fund book, kept by Nell");
    default: return LOCTEXT("FundBea", "Fund book, kept by Bea");
    }
}

const TArray<FTNWKPaperDocument>& FTNWKPaperDocument::All()
{
    static const TArray<FTNWKPaperDocument> Papers = []()
    {
        TArray<FTNWKPaperDocument> Out;
        {
            // The heading is from docs/VISUAL_REQUIREMENTS.html and the order is the sentence Bea reads out in
            // docs/DIALOGUE_DRAFT.md (P02). Harker's signature and office are the bible's.
            FTNWKPaperDocument& Notice = Out.AddDefaulted_GetRef();
            Notice.Id = FName(TEXT("meridian_notice"));
            Notice.Label = LOCTEXT("NoticeLabel", "Meridian's notice");
            Notice.Masthead = LOCTEXT("NoticeMasthead", "Meridian Land and Transit");
            Notice.Headline = LOCTEXT("NoticeHeadline", "Notice to the residents of Mercy");
            Notice.Body.Add(LOCTEXT("NoticeOffice", "Regional Acquisitions"));
            Notice.Body.Add(LOCTEXT("NoticeBody", "All persons presently occupying the premises known as Mercy are directed to vacate."));
            Notice.Signature = LOCTEXT("NoticeSigned", "Gideon Harker, Regional Acquisitions Director");
            Notice.Stock = ETNWKPaperStock::Meridian;
            Notice.FromMission = FName(TEXT("P02"));
        }
        return Out;
    }();
    return Papers;
}

#undef LOCTEXT_NAMESPACE
