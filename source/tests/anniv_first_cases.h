void anniversaryFirstScenarios(int size) {
    {
        Table t(201,size);auto& p=t.player();
        p.setToken(0,1);p.addHandCards(5,{0,1,2,3,4});
        auto spell=findAction(t,20104,[](const Action& a){return a.args_size()==1;});
        int step=STEP_INIT;
        p.p_magic_skill(step,&spell);t.settle();
        require(p.getRoleID()==202 && p.getToken(1)==2 && p.getHandCardNum()==4,"cardinal transforms, caps hand and gains relics");
        require(t.player(1).getHandCardMax()==5,"forge aura reduces unhealed hand cap");
        t.player(1).addCrossNum(2);
        require(t.player(1).getHandCardMax()==6,"aura leaves healed heroes alone");
        auto reverse=findAction(t,20203,[](const Action& a){return a.dst_ids_size()==2&&a.dst_ids(0)==1&&a.dst_ids(1)==1;});
        step=STEP_INIT;p.p_magic_skill(step,&reverse);t.settle();
        require(p.getRoleID()==201 && p.getToken(0)==2 && p.hasAdditionalAction(),"reverse transformation and attack");
    }
    {
        Table t(202,size);auto& p=t.player();auto& victim=t.player(1);
        victim.addCrossNum(1);victim.addHandCards(6,{0,1,2,3,4,5});victim.subCrossNum(1);
        t.settle();
        require(victim.getHandCardNum()==5 && t.game.getTeamArea()->getMorale(BLUE)==14,"forge aura resolves hand overflow when healing is spent");
        p.addCrossNum(1);t.settle();require(t.game.getTeamArea()->getMorale(RED)==14,"forge lost morale due to gained healing");
        t.game.getTeamArea()->setMorale(RED,1);
        p.addCrossNum(1);t.settle();require(t.game.getTeamArea()->getMorale(RED)==1,"forge healing morale loss respects printed floor");
    }
    {
        Table t(203,size);auto& p=t.player();int step=STEP_INIT;
        p.p_before_turn_begin(step,2);t.settle();
        require(p.getCoverCardNum()==3,"starting relics independent of first player");
        p.setToken(0,2);p.addHandCards(1,{100});
        auto spell=findAction(t,20302,[](const Action&){return true;});
        step=STEP_INIT;p.p_magic_skill(step,&spell);t.settle();
        require(p.getToken(0)==0 && p.checkOneHandCard(192)==GE_SUCCESS,"three history generates book");
        t.game.setStateMoveOneCardNotToHand(0,DECK_HAND,-1,DECK_DISCARD,192,0,CAUSE_USE,true);t.settle();
        require(!t.game.discardContains(192) && p.getHandCardNum()==0,"book leaves game when discarded");
    }
    {
        Table t(204,size);int step=STEP_INIT;
        t.player().p_before_turn_begin(step,1);t.settle();
        require(t.player().getCoverCardNum()==6,"ranger starts with six bullets");
        t.player().p_before_turn_begin(step,0);t.settle();
        require(t.player().getCoverCardNum()==6,"ranger does not receive fresh bullets each turn");
    }
    {
        Table t(205,size,0,1,6);auto& p=t.player();int step=STEP_INIT;
        p.p_before_turn_begin(step,0);require(p.getCrossMax()==3,"holy teammate increases max healing");
        p.setToken(0,2);p.setCrystal(1);
        auto spell=findAction(t,20507,[](const Action& a){return a.dst_ids_size()==2&&a.dst_ids(0)==0&&a.dst_ids(1)==1;});
        p.p_magic_skill(step,&spell);t.settle();
        require(p.getToken(0)==0 && p.getCrystal()==0 && t.player(1).getHandCardNum()==1,"inquisitor spends tokens and draws for chosen seats");
    }
    {
        Table t(206,size);auto& p=t.player();
        require(p.getToken(0)==1 && p.getHandCardMax()==6,"star witch starts with stars");
        int earth=-1;for(int i=0;i<CARDSUM;++i)if(getCardByID(i)->getElement()==ELEMENT_EARTH){earth=i;break;}
        p.addHandCards(1,{earth});auto spell=findAction(t,20602,[](const Action& a){return a.dst_ids_size()==0;});
        int step=STEP_INIT;p.p_magic_skill(step,&spell);t.settle();
        require(p.getCrossNum()==1 && p.getHandCardNum()==1 && p.hasAdditionalAction(),"single earth star ring heals and redraws");
    }
    {
        Table t(207,size);auto& p=t.player();
        Cards pair;
        for(int x=0;x<CARDSUM&&pair.empty();++x)if(getCardByID(x)->getType()==TYPE_MAGIC)
            for(int y=0;y<CARDSUM;++y)if(y!=x&&getCardByID(x)->getElement()==getCardByID(y)->getElement()){pair={x,y};break;}
        p.addHandCards(2,pair);
        auto spell=findAction(t,20701,[](const Action&){return true;});
        int step=STEP_INIT;p.p_magic_skill(step,&spell);t.settle();
        require(p.getHandCardNum()==1 && p.hasAdditionalAction(),"battle mage matching magic grants extra attack");
        require(localSkillActions(t.game,p,ACTION_MAGIC,false).empty(),"battle mage cannot repeat exchange");
    }
    {
        Table t(208,size);auto& p=t.player();int spell=-1,light=-1;
        for(int i=0;i<CARDSUM;++i){auto c=getCardByID(i);if(c->getType()!=TYPE_MAGIC)continue;
            if(c->getName()==NAME_HOLYLIGHT)light=i;else spell=i;}
        p.addHandCards(2,{spell,light});
        auto choices=localSkillActions(t.game,p,ACTION_ATTACK,false);
        std::set<int> legal;
        for(const auto& m:choices)if(m.action.action_id()==20801){
            require(m.action.card_ids(0)==spell,"hunter cannot convert holy light");
            legal.insert(m.action.dst_ids(0));
        }
        require(legal.size()==size/2,"hunter conversion can target all opponents");
        t.player(1).addHandCards(1,{5});t.prefer(20802);
        CONTEXT_TIMELINE_1 attack{};attack.attack.cardID=0;attack.attack.isActive=true;attack.attack.srcID=0;attack.attack.dstID=1;
        int step=STEP_INIT;p.p_timeline_1(step,&attack);t.settle();
        require(t.player(1).getHandCardNum()==0 && p.checkOneCoverCard(5)==GE_SUCCESS,"hunter captures target's chosen card");
    }
    {
        Table t(209,size);auto& p=t.player();
        p.addCrossNum(1);p.addCrossNum(1);
        require(!p.getCrossNum()&&p.getToken(0)==1&&p.tapped(),"templar overflow converts heal to sacred seal and enters flame");
    }
}
