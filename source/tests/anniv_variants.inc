namespace {
void answerOptions(Table& table,const std::function<int(int,int,const LocalSkillResponses&)>& select){
    table.answer=[&table,select](int seat,const Command& cmd){
        auto rows=localSkillResponses(table.game,table.player(seat),cmd);
        int i=select(seat,cmd.respond_id(),rows);
        return i>=0 && i<int(rows.choices.size()) ? rows.choices[i].reply:Respond{};
    };
}
void exerciseAnnivVariants(int size){
    int step=STEP_INIT;
    Table trick(226,size,0,227);
    auto& owner=trick.player();
    owner.addHandCards(2,{0,45});
    answerOptions(trick,[](int,int kind,const LocalSkillResponses& r){
        if(kind==22603)for(size_t i=0;i<r.choices.size();++i)if(r.choices[i].reply.dst_ids_size()==2)return int(i);
        return -1;
    });
    require(owner.p_after_magic(step,0)==GE_URGENT,"Tricky mandatory after magic");
    trick.settle();
    int traps=0;
    for(int t=0;t<size;++t)if(trick.player(t).checkBasicEffectByName(EFFECT_TRICKY)==GE_SUCCESS){
        ++traps;require(t!=1 && trick.player(t).getPrintedBasicEffects().empty(),"hidden Tricky cannot act as its printed card");
    }
    require(traps==2 && owner.v_shield(0,&trick.player(1))!=GE_SUCCESS,"Tricky two distinct eligible seats and spirit immunity");
    if(size==6){
        for(int i=0;i<6;++i)if(i!=1 && trick.player(i).checkBasicEffectByName(EFFECT_TRICKY)!=GE_SUCCESS)
            trick.player(i).addBasicEffect(90+i,0,22603);
        step=STEP_INIT;require(owner.p_turn_end(step,0)==GE_URGENT,"Trick or Treat five-card threshold");
        trick.settle();
        for(int i=0;i<size;++i)require(trick.player(i).checkBasicEffectByName(EFFECT_TRICKY)!=GE_SUCCESS,"Trick or Treat removes all");
    }
    Table tide(227,size);
    auto& spirit=tide.player();spirit.setCrystal(1);spirit.addHandCards(2,{45,22});
    auto cast=findAction(tide,22706,[](const Action& a){return a.dst_ids(0)==1;});
    step=STEP_INIT;require(spirit.p_magic_skill(step,&cast)==GE_URGENT,"sea priest cast");
    tide.settle();
    require(!spirit.getEnergy() && spirit.getHandCardNum()==0 && tide.player(1).checkBasicEffectByName(DI_ZHI_FENG_YIN)==GE_SUCCESS,
            "sea priest places seal and discards after casting");
    tide.player(1).addHandCards(1,{4});
    tide.game.setStateMoveOneCardNotToHand(1,DECK_HAND,-1,DECK_DISCARD,4,1,CAUSE_USE,true);
    tide.settle();require(spirit.getToken(0)==1 && tide.player(1).getHandCardNum()==3,"borrowed seal triggers without sealer, grants tide");
    Table sword(228,size);
    auto& child=sword.player();
    auto& pile=sword.game.drawPile();pile.deleteOne(22);int top=22;pile.push(1,&top);
    CONTEXT_TIMELINE_2_HIT hit{};hit.attack.srcID=0;hit.attack.dstID=1;hit.attack.isActive=true;
    child.p_timeline_2_hit(step,&hit);
    answerOptions(sword,[](int,int kind,const LocalSkillResponses&){return kind==22803?0:-1;});
    step=STEP_INIT;require(child.p_after_turn_end(step,0)==GE_URGENT,"sword oath reveal and claim");
    sword.settle();require(child.getRoleID()==1 && child.getCrystal()==2 && child.checkOneHandCard(22)==GE_SUCCESS &&
                          !sword.game.discardContains(22),"sword permanent transformation without duplicate card");
    require(anniversaryNextSeat(sword.game,1)==0 && anniversaryNextSeat(sword.game,1)==1,"one inserted turn resumes original order");
    Table glutton(229,size);
    glutton.player().addHandCards(1,{4});glutton.player(2).addHandCards(1,{22});
    answerOptions(glutton,[](int,int kind,const LocalSkillResponses&){return kind==22904?0:-1;});
    glutton.game.setStateMoveOneCardNotToHand(2,DECK_HAND,-1,DECK_DISCARD,22,2,CAUSE_USE,true);
    glutton.settle();require(glutton.player().checkOneHandCard(22)==GE_SUCCESS && glutton.player().getHandCardNum()==1 &&
                              glutton.player(2).getHandCardNum()==0 && !glutton.game.discardContains(22),"teammate missile retrieval is paid and unique");
    Table greedy(230,size);greedy.player().addHandCards(1,{4});
    auto hole=findAction(greedy,23001,[](const Action& a){return a.dst_ids(0)==1;});
    step=STEP_INIT;greedy.player().p_magic_skill(step,&hole);greedy.settle();
    require(greedy.game.getTeamArea()->getCrystal(RED)==1 && greedy.player(1).getHandCardNum()==2 &&
            greedy.player().containsAction(23001),"black hole damage, crystal and follow-up");
    Table sloth(231,size);
    sloth.player().addHandCards(3,{34,35,5});
    require(slothMissilePairs(sloth.player()).size()==1,"only same-element pair");
    Respond pair;pair.add_card_ids(34);pair.add_card_ids(35);
    require(playSlothMissilePair(sloth.game,sloth.player(),pair,1),"valid two-card missile response");sloth.settle();
    require(sloth.player().getHandCardNum()==1 && sloth.player().v_extract(nullptr,nullptr)!=GE_SUCCESS,"sloth conversion cost and extraction prohibition");
    Table envy(232,size);envy.player().addHandCards(1,{45});
    require(envy.player().v_remissile(45)==GE_SUCCESS,"envy converts earth attacks");
    step=STEP_INIT;envy.player().p_timeline_2_hit(step,&hit);require(envy.player().containsAction(23202),"envy missile quota on hit");
    Table curse(233,size);curse.player().addHandCards(2,{22,45});
    answerOptions(curse,[](int,int kind,const LocalSkillResponses& rows){
        if(kind==23303)return 0;
        if(kind==23301)for(size_t i=0;i<rows.choices.size();++i)if(rows.choices[i].reply.dst_ids(0)==1)return int(i);
        return -1;
    });
    auto fire=findAction(curse,23301,[](const Action&){return true;});
    step=STEP_INIT;curse.player().p_magic_skill(step,&fire);curse.settle();
    require(curse.player().getCoverCardNum()==1 && curse.player().getHandCardNum()==0 && curse.player(1).getHandCardNum()==1,
            "curse deals damage, chants, draws and discards");
    Table archer(234,size);
    CONTEXT_TIMELINE_1 c{};c.attack.srcID=0;c.attack.dstID=1;c.attack.cardID=5;c.hitRate=RATE_NORMAL;
    archer.player().p_timeline_1(step,&c);require(c.hitRate==RATE_NOREATTACK,"EX archer wind prevents counterattack");
    Table blades(212,size);blades.player(1).addHandCards(2,{200,201});
    auto b=bladeAttackCard(200,ELEMENT_FIRE);
    require(b>=0 && getCardByID(b)->getProperty()==PROPERTY_BLOOD && bladeAttackCard(200,ELEMENT_WIND)<0,"two blade elements and blood fate");
    blades.game.setStateMoveOneCardToHand(1,DECK_HAND,2,DECK_HAND,201,{HARM_NONE,1,1,0},false);
    blades.settle();require(blades.player(2).checkOneHandCard(201)==GE_SUCCESS,"ordinary blade transfer");
    blades.game.setStateMoveOneCardNotToHand(1,DECK_HAND,-1,DECK_DISCARD,200,1,CAUSE_USE,true);
    blades.settle();require(!blades.game.discardContains(200) && blades.player(1).getHandCardNum()==3,"departed blade erodes holder without entering discard");
    blades.game.setStateMoveOneCardNotToHand(2,DECK_HAND,3,DECK_COVER,201,2,22603,false);
    blades.settle();require(!blades.player(3).getCoverCardNum() && blades.player(3).getHandCardNum()==1,"side placement erodes recipient once");
    std::cout<<size/2<<"v"<<size/2<<": 9 anniversary roles, weapon transfers and dual elements verified\n";
}
}
