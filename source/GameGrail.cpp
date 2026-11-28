#include "stdafx.h"

#include "GameGrail.h"
#include "offline_bridge.h"
#include "GrailState.h"
#include "zLogger.h"
#include "role/JianSheng.h"
#include "role/AnniversaryHero.h"
#include "role/AnnivVariants.h"
#include "role/AnnivFirst.h"
#include "role/AnnivMiddle.h"
#include "role/AnnivLate.h"
#include "role/AnnivExtras.h"
#include "role/AnSha.h"
#include "role/KuangZhan.h"
#include "role/FengYin.h"
#include "role/YuanSu.h"
#include "role/ShengNv.h"
#include "role/SiLing.h"
#include "role/ShengQiang.h"
#include "role/MoDao.h"
#include "role/spMoDao.h"
#include "role/MaoXian.h"
#include "role/GongNv.h"
#include "role/ShenGuan.h"
#include "role/MoJian.h"
#include "role/LingHun.h"
#include "role/TianShi.h"
#include "role/XianZhe.h"
#include "role/WuNv.h"
#include "role/LingFu.h"
#include "role/GeDou.h"
#include "role/QiDao.h"
#include "role/ZhongCai.h"
#include "role/HongLian.h"
#include "role/MoGong.h"
#include "role/JianDi.h"
#include "role/YongZhe.h"
#include "role/MoQiang.h"
#include "role/DieWu.h"
#include "role/LingHun.h"
#include "role/NvWuShen.h"
#include "role/YingLingRenXing.h"
#include "role/MoNv.h"
#include "role/ShiRen.h"
#include "role/JingLingSheShou.h"
#include "role/YinYang.h"
#include "role/XueJian.h"
#include "role/YueNv.h"
#include "role/ShouLing.h"
#include "role/ShengGong.h"


PlayerEntity* GameGrail::createRole(int id, int roleID, int color)
{
    if(roleID>=201 && roleID<=209) return createAnnivFirst(this,id,roleID,color);
    if(roleID>=210 && roleID<=219) return createAnnivMiddle(this,id,roleID,color);
    if(roleID>=220 && roleID<=225) return createAnnivLate(this,id,roleID,color);
    if(roleID>=226 && roleID<=227) return createAnnivExtras(this,id,roleID,color);
    if(roleID>=228 && roleID<=234) return createAnnivVariants(this,id,roleID,color);
	switch(roleID)
	{
	case 1:
		return new JianSheng(this,id,color);
		break;
	case 2:
		return new KuangZhan(this,id,color);
		break;
	case 3:
		return new GongNv(this,id,color);
		break;
	case 4:
		return new FengYin(this,id,color);
		break;
	case 5:
		return new AnSha(this,id,color);
		break;
	case 6:
		return new ShengNv(this,id,color);
		break;
	case 7:
		return new TianShi(this,id,color);
		break;
	case 8:
		return new MoDao(this,id,color);
		break;
	case 108:
		return new spMoDao(this,id,color);
		break;
	case 9:
		return new MoJian(this,id,color);
		break;
	case 10:
		return new ShengQiang(this, id, color);
		break;
	case 11:
		return new YuanSu(this,id,color);
		break;
	case 12:
		return new MaoXian(this,id,color);
		break;
	case 13:
		return new SiLing(this,id,color);
		break;
	case 14:
		return new ZhongCai(this,id,color);
		break;
	case 15:
		return new ShenGuan(this,id,color);
		break;
	case 16:
		return new QiDao(this,id,color);
		break;
	case 17:
		return new XianZhe(this,id,color);
		break;
	case 18:
		return new LingFu(this,id,color);
		break;
	case 19:
		return new JianDi(this,id,color);
		break;
	case 20:
		return new GeDou(this,id,color);
		break;

	case 21:
		return new YongZhe(this,id,color);
		break;
	case 22:
		return new LingHun(this,id,color);
		break;
	case 23:
		return new WuNv(this,id,color);
		break;
	case 24:
		return new DieWu(this,id,color);
		break;
	case 25:
		return new NvWuShen(this, id, color);
		break;
	case 26:
		return new MoGong(this,id,color);
		break;
	case 27:
		return new YingLingRenXing(this, id, color);
		break;
	case 28:
		return new HongLian(this,id,color);
		break;
	case 29:
		return new MoQiang(this,id,color);
		break;
	case 30:
		return new MoNv(this,id,color);
		break;
	case 31:
		return new ShiRen(this, id, color);
		break;
	case 32:
		return new JingLingSheShou(this, id, color);
		break;
	case 33:
		return new YinYang(this, id, color);
		break;
	case 34:
		return new XueJian(this, id, color);
		break;
	case 35:
		return new YueNv(this, id, color);
		break;
	case 36:
		return new ShouLing(this, id, color);
		break;
	case 37:
		return new ShengGong(this, id, color);
		break;
	}
	throw GE_INVALID_ROLEID;
}

void TeamArea::initialTeam()
{
    this->moraleBLUE = 15;
    this->moraleRED = 15;
    this->gemBLUE = 0;
    this->gemRED = 0;
    this->crystalBLUE = 0;
    this->crystalRED = 0;
    this->cupBLUE = 0;
    this->cupRED = 0;
}

void TeamArea::setCrystal(int color, int value)
{
    if(color == RED && value+gemRED<=5)
        this->crystalRED = value;
    else if(color == BLUE && value+gemBLUE<=5)
        this->crystalBLUE = value;
}

void TeamArea::setCup(int color, int value)
{
    if(color == RED)
        this->cupRED = value;
    else if(color == BLUE)
        this->cupBLUE = value;
}

void TeamArea::setGem(int color, int value)
{
    if(color == RED && value+crystalRED<=5)
        this->gemRED = value;
    else if(color == BLUE && value+crystalBLUE<=5)
        this->gemBLUE = value;
}

void TeamArea::setMorale(int color, int value)
{
    if(value<0)
        value=0;
    if(color == RED)
        this->moraleRED = value;
    else if(color == BLUE)
        this->moraleBLUE = value;
}

GameGrail::GameGrail(GameGrailConfig *config) : playing(false), roleInited(false), interrupted(false), dying(false), gameover(false), dead(false)
{
	m_gameId = config->getTableId();
	m_gameName = config->getTableName();
	m_roundId = 0;
	m_maxPlayers = config->maxPlayers;
	for(int i = 0; i < m_maxPlayers; i++){
		m_playerContexts[i] = new GameGrailPlayerContext;
	}
	m_roleStrategy = config->roleStrategy;
	m_spMoDao = config->spMoDao;
	m_firstExtension = config->firstExtension;
	m_secondExtension = config->secondExtension;
	m_seatMode = config->seatMode;
	m_silence = config->silence;

	m_responseTime = 60;
	m_maxAttempts = 1;
	m_teamArea = new TeamArea;
	initDecks();
	room_info.set_room_id(m_gameId);
	pushGameState(new StateWaitForEnter);
}

GameGrail::~GameGrail()
{
	while(!m_states.empty()){
		popGameState();
	}
	ztLoggerWrite(ZONE, e_Information, "GameGrail::~GameGrail() GameGrail [%d] states deleted", m_gameId);
	for(int i=0; i<m_maxPlayers; i++){
		SAFE_DELETE(m_playerContexts[i]);
	}
	m_playerContexts.clear();
	ztLoggerWrite(ZONE, e_Information, "GameGrail::~GameGrail() GameGrail [%d] playerContexts deleted", m_gameId);
	for(int i=0; i<m_maxPlayers; i++){
		SAFE_DELETE(m_playerEntities[i]);
	}
	m_playerEntities.clear();
	ztLoggerWrite(ZONE, e_Information, "GameGrail::~GameGrail() GameGrail [%d] playerEntities deleted", m_gameId);
	m_guestList.clear();
	SAFE_DELETE(m_teamArea);
	ztLoggerWrite(ZONE, e_Information, "GameGrail::~GameGrail() GameGrail [%d] teamArea deleted", m_gameId);
	SAFE_DELETE(pile);
	SAFE_DELETE(discard);
	ztLoggerWrite(ZONE, e_Information, "GameGrail::~GameGrail() GameGrail [%d] piles deleted", m_gameId);
}

void GameGrail::pushGameState(GrailState* state)
{
	if (state->state==STATE_TAP && executingState && executingState->state==STATE_BOOT) {
		auto* change=static_cast<StateTap*>(state)->context;
		change->tappedFromBootWithOneCard=change->tap && change->id==getCurrentPlayerID() &&
		    getPlayerEntity(change->id)->getHandCardNum()==1;
	}
	m_states.push(state);
}

int GameGrail::popGameState_if(int state)
{
	if(topGameState()->state == state){
        popGameState();
		return GE_SUCCESS;
	}
	ztLoggerWrite(ZONE, e_Error, "[Table %d] Attempt to pop state: %d, but current state: %d"
		, m_gameId, state, topGameState()->state);
	return GE_INCONSISTENT_STATE;
}

int GameGrail::getReply(int id, void* &reply)
{
	std::map<int, GameGrailPlayerContext*>::iterator iter;
	if((iter=m_playerContexts.find(id)) == m_playerContexts.end()){
		return GE_INVALID_PLAYERID;
	} 
	if (!m_ready[id]) {
		return GE_NO_REPLY;
	}
	reply = iter->second->getBuf();
	return reply ? GE_SUCCESS : GE_NO_REPLY;
}

//FIXME: 现阶段只支持也只需支持以下情况：
//从牌堆、基础状态、别人手牌移入手牌
//手牌移出至弃牌堆、基础状态、别人手里、盖牌
int GameGrail::setStateMoveCards(int srcOwner, int srcArea, int dstOwner, int dstArea, int howMany, vector< int > cards, HARM harm, bool isShown)
{
	if(dstArea==DECK_BASIC_EFFECT && getPlayerEntity(dstOwner)->getRoleID()==227)return GE_INVALID_PLAYERID;
	PlayerEntity *src;
	int ret;
	bool updated = false;
	//check whether exists

	GameInfo update_info;

	switch(srcArea)
	{
	case DECK_PILE:
        {
            int replacement=-1;
            if(roleInited && howMany>0 && dstArea==DECK_HAND && harm.type!=HARM_NONE)
                for(int i=0;i<getGameMaxPlayers() && replacement<0;++i)
                    if(auto* hero=dynamic_cast<AnniversaryHero*>(getPlayerEntity(i)))
                        replacement=hero->replaceHarmDraw(dstOwner,harm);
            drawCardsFromPile(howMany-(replacement>=0),cards);
            if(replacement>=0) cards.insert(cards.begin(),replacement);
        }
		update_info.set_pile(pile->get_size());
		updated = true;
		break;
	case DECK_HAND:
		src = getPlayerEntity(srcOwner);
		if(GE_SUCCESS != (ret = src->checkHandCards(howMany, cards))){
			throw ret;
		}
		break;
	case DECK_BASIC_EFFECT:
		src = getPlayerEntity(srcOwner);
		if(GE_SUCCESS != (ret = src->checkBasicEffectByCard(cards[0]))){
			return ret;
		}
		break;
	case DECK_COVER:
		src = getPlayerEntity(srcOwner);
		if(GE_SUCCESS != (ret = src->checkCoverCards(howMany, cards))){
			throw ret;
		}
		break;
	case DECK_DISCARD:
		if(howMany<1 || static_cast<int>(cards.size())!=howMany)return GE_INVALID_CARDID;
		for(size_t i=0;i<cards.size();++i)
			if(!discard->contains(cards[i]) || std::find(cards.begin(),cards.begin()+i,cards[i])!=cards.begin()+i)
				return GE_INVALID_CARDID;
		for(int card:cards)discard->deleteOne(card);
		update_info.set_discard(discard->get_size());
		updated = true;
		break;
	default:
		return GE_NOT_SUPPORTED;
	}
	//src hand change->show hand->dst hand change->dst hand overload, but stack is LIFO
	if(srcArea==DECK_HAND && dstArea!=DECK_HAND){
		auto blade=std::find_if(cards.begin(),cards.end(),isDualBlade);
		if(blade!=cards.end()){
			const int weapon=*blade;
			cards.erase(blade);
			if(!cards.empty()){
				ret=setStateMoveCards(srcOwner,srcArea,dstOwner,dstArea,cards.size(),cards,harm,isShown);
				if(ret!=GE_SUCCESS)return ret;
			}
			int side=dstArea==DECK_BASIC_EFFECT || dstArea==DECK_COVER ? dstOwner : -1;
			int declared=bladeUsedAs[weapon-200];
			bladeUsedAs[weapon-200]=-1;
			if(declared<0 && side<0 && roleInited){
				for(int i=0;i<getGameMaxPlayers();++i){
					auto* hero=dynamic_cast<AnniversaryHero*>(getPlayerEntity(i));
					if(!hero || hero->getRoleID()!=212)continue;
					int skill=weapon==200?21206:21207;
					auto elements=bladeElements(weapon);
					const char* labels[]={"","风系血命格","水系血命格","火系血命格","地系血命格","雷系血命格"};
					std::vector<AnnivOption> choices;
					for(int e:elements)choices.push_back({skill,{},{},{e},12,labels[e]});
					int index=hero->askAs(srcOwner,skill,choices,false);
					declared=bladeAttackCard(weapon,elements[index<0?0:index]);
					break;
				}
			}
			annivBladeLeaves(this,srcOwner,weapon,side);
			if(isShown)pushGameState(new StateShowHand(srcOwner,1,{declared<0?weapon:declared},harm));
			pushGameState(new StateHandChange(srcOwner,CHANGE_REMOVE,1,{weapon},harm,dstArea));
			return GE_SUCCESS;
		}
	}
	// The Book of History leaves play whenever it leaves its owner's hand.
	if (srcArea == DECK_HAND) {
		auto book = std::find(cards.begin(), cards.end(), 192);
		if (book != cards.end()) {
			cards.erase(book);
			if (!cards.empty()) {
				ret = setStateMoveCards(srcOwner,srcArea,dstOwner,dstArea,int(cards.size()),cards,harm,isShown);
				if (ret != GE_SUCCESS) return ret;
			}
			if (isShown) pushGameState(new StateShowHand(srcOwner,1,{192},harm));
			pushGameState(new StateHandChange(srcOwner,CHANGE_REMOVE,1,{192},harm,dstArea));
			return GE_SUCCESS;
		}
	}
	if(roleInited && dstArea==DECK_DISCARD && (srcArea==DECK_HAND || srcArea==DECK_COVER)){
		auto* missile=harm.cause==CAUSE_USE?dynamic_cast<StateMissiled*>(topGameState()):nullptr;
		if(missile){
			for(int c:cards)if(getCardByID(c)->getName()==NAME_MISSILE)missile->usedMissile(srcOwner,c);
		}else anniversaryPublicDiscard(*this,srcOwner,cards,harm.cause);
	}
	switch(dstArea)
	{
	case DECK_DISCARD:
		ret = discard->push(howMany, &cards[0]);
		update_info.set_discard(discard->get_size());
		updated = true;
		break;
	case DECK_HAND:
		pushGameState(new StateHandChange(dstOwner, CHANGE_ADD, howMany, cards, harm, srcArea));
		break;
	case DECK_BASIC_EFFECT:
		pushGameState(new StateBasicEffectChange(dstOwner, CHANGE_ADD, cards[0], harm.srcID, harm.cause));	
		break;
	case DECK_COVER:
		pushGameState(new StateCoverChange(dstOwner, CHANGE_ADD, howMany, cards, harm, srcArea));
		break;
	default:
		return GE_NOT_SUPPORTED;
	}
	switch(srcArea)
	{
	case DECK_PILE:
		break;
	case DECK_HAND:
		if(isShown){
			pushGameState(new StateShowHand(srcOwner, howMany, cards, harm));
		}
		pushGameState(new StateHandChange(srcOwner, CHANGE_REMOVE, howMany, cards, harm, dstArea));
		break;
	case DECK_BASIC_EFFECT:
		pushGameState(new StateBasicEffectChange(srcOwner, CHANGE_REMOVE, cards[0], harm.srcID, harm.cause));
		break;
	case DECK_COVER:
		pushGameState(new StateCoverChange(srcOwner, CHANGE_REMOVE, howMany, cards, harm, dstArea));
		break;
	case DECK_DISCARD:
		break;
	default:
		return GE_NOT_SUPPORTED;
	}
	if(updated){
		sendMessage(-1, MSG_GAME, update_info);
	}

	return GE_SUCCESS;
}

int GameGrail::setStateMoveCardsToHand(int srcOwner, int srcArea, int dstOwner, int dstArea, int howMany, vector< int > cards, HARM harm, bool isShown)
{
	if(howMany <= 0)
		return GE_SUCCESS;
	return setStateMoveCards(srcOwner, srcArea, dstOwner, dstArea, howMany, cards, harm, isShown);
}

int GameGrail::setStateMoveOneCardToHand(int srcOwner, int srcArea, int dstOwner, int dstArea, int cardID, HARM harm, bool isShown)
{
	vector< int > wrapper(1);
	wrapper[0] = cardID;
	return setStateMoveCards(srcOwner, srcArea, dstOwner, dstArea, 1, wrapper, harm, isShown);
}

int GameGrail::setStateMoveCardsNotToHand(int srcOwner, int srcArea, int dstOwner, int dstArea, int howMany, vector< int > cards, int doerID, int cause, bool isShown)
{
	if(howMany <= 0)
		return GE_SUCCESS;
	HARM harm;
	harm.type = HARM_NONE;
	harm.point = howMany;
	harm.srcID = doerID;
	harm.cause = cause;
	return setStateMoveCards(srcOwner, srcArea, dstOwner, dstArea, howMany, cards, harm, isShown);
}

int GameGrail::setStateMoveOneCardNotToHand(int srcOwner, int srcArea, int dstOwner, int dstArea, int cardID, int doerID, int cause, bool isShown)
{
	vector< int > wrapper(1);
	wrapper[0] = cardID;
	HARM harm;
	harm.type = HARM_NONE;
	harm.point = 1;
	harm.srcID = doerID;
	harm.cause = cause;
	return setStateMoveCards(srcOwner, srcArea, dstOwner, dstArea, 1, wrapper, harm, isShown);
}

int GameGrail::setStateChangeMaxHand(int dstID, bool using_fixed, bool fixed, int howmany, int handCardsRange)
{
	PlayerEntity *dst = getPlayerEntity(dstID);

	if (using_fixed)
		dst->setHandCardsMaxFixed(fixed, howmany);
	else
		dst->addHandCardsRange(handCardsRange);
	GameInfo game_info;
	Coder::handcardMaxNotice(dstID, dst->getHandCardMax(), game_info);
	sendMessage(-1, MSG_GAME, game_info);

	HARM harm;
	harm.cause = 0;
	harm.point = 0;
	harm.srcID = dstID;
	harm.type = HARM_NONE;
	return setStateHandOverLoad(dstID, harm);
}

int GameGrail::drawCardsFromPile(int howMany, vector< int > &cards)
{	
	int out[CARDBUF];
	//牌堆耗完
	if(GE_SUCCESS != pile->pop(howMany,out)){
		int temp[CARDSUM];
		int outPtr;
		int pilePtr;
		outPtr = pile->popAll(out);
		pilePtr = discard->popAll(temp);
		pile->push(pilePtr, temp);
		pile->randomize();
		if(GE_SUCCESS != pile->pop(howMany-outPtr,out+outPtr)){
			ztLoggerWrite(ZONE, e_Error, "[Table %d] Running out of cards.", m_gameId);
			throw GE_CARD_NOT_ENOUGH;
		}
	}
	cards = vector< int >(out, out+howMany);
	return GE_SUCCESS;
}

std::vector<int> GameGrail::revealAndHoldTop(int source,int count)
{
	std::vector<int> cards;
	count=std::min(count,pile->get_size()+discard->get_size());
	if(count<=0)return cards;
	drawCardsFromPile(count,cards);
	CardMsg shown;
	Coder::showCardNotice(source,count,cards,shown);
	sendMessage(-1,MSG_CARD,shown);
	GameInfo update;
	update.set_discard(discard->get_size());
	update.set_pile(pile->get_size());
	sendMessage(-1,MSG_GAME,update);
	return cards;
}

void GameGrail::discardHeld(const std::vector<int>& cards) {
	if(cards.empty())return;
	auto held=cards;
	discard->push(int(held.size()),held.data());
	GameInfo update;
	update.set_discard(discard->get_size());
	sendMessage(-1,MSG_GAME,update);
}

std::vector<int> GameGrail::revealTopToDiscard(int source,int count,int skill) {
	auto shown=revealAndHoldTop(source,count);
	discardHeld(shown);
	return shown;
}

int GameGrail::setStateHandOverLoad(int dstID, HARM harm)
{
	PlayerEntity *dst = getPlayerEntity(dstID);
	if(!dst){
		return GE_INVALID_PLAYERID;
	}
	int overNum = dst->getHandCardNum() - dst->getHandCardMax();
	if (overNum <= 0){
		return GE_SUCCESS;
	}
	harm.point = overNum;
	pushGameState(new StateRequestHand(dstID, harm,-1,2,false,false,true));
	return GE_URGENT;
}

int GameGrail::setStateCoverOverLoad(int dstID)
{
	PlayerEntity *dst = getPlayerEntity(dstID);
	if(!dst){
		return GE_INVALID_PLAYERID;
	}
	int overNum = dst->getCoverCardNum() - dst->getCoverCardMax();
	if (overNum <= 0){
		return GE_SUCCESS;
	}
	HARM move;
	move.type = HARM_NONE;
	move.cause = CAUSE_OVERLOAD;
	move.point = overNum;
	move.srcID = dstID;
	pushGameState(new StateRequestCover(dstID, move));
	return GE_URGENT;
}

void GameGrail::gainTeamStones(int source, int gems, int crystals) {
    const int color = getPlayerEntity(source)->getColor();
    const int before = m_teamArea->getEnergy(color);
    m_teamArea->setGem(color,m_teamArea->getGem(color) + gems);
    m_teamArea->setCrystal(color,m_teamArea->getCrystal(color) + crystals);
    performance[source].created += m_teamArea->getEnergy(color) - before;
}

void GameGrail::gainPersonalStones(int source, int recipient, int gems, int crystals) {
    auto& player = *getPlayerEntity(recipient);
    const int before = player.getEnergy();
    player.setGem(player.getGem() + gems);
    player.setCrystal(player.getCrystal() + crystals);
    performance[source].created += player.getEnergy() - before;
}

void GameGrail::refineStones(int source, int recipient, int gems, int crystals) {
    auto& player = *getPlayerEntity(recipient);
    const int color = player.getColor();
    const int before = player.getEnergy();
    m_teamArea->setGem(color,m_teamArea->getGem(color) - gems);
    m_teamArea->setCrystal(color,m_teamArea->getCrystal(color) - crystals);
    player.setGem(player.getGem() + gems);
    player.setCrystal(player.getCrystal() + crystals);
    performance[source].refined += player.getEnergy() - before;
}

void GameGrail::gainCup(int source) {
    const int color = getPlayerEntity(source)->getColor();
    m_teamArea->setCup(color,m_teamArea->getCup(color) + 1);
    ++performance[source].cups;
}

int GameGrail::setStateUseCard(int cardID, int dstID, int srcID, bool stay, bool realCard, CardTiming timing)
{
    lastPlayed[srcID] = {cardID,timing};
	network::CardMsg use_card;
	Coder::useCardNotice(cardID, dstID, srcID, use_card, realCard);
	sendMessage(-1, MSG_CARD, use_card);
	if(realCard){	
		if(getPlayerEntity(srcID)->getRoleID()==32 || getPlayerEntity(srcID)->getRoleID()==213)
		{
			list <int> covers = getPlayerEntity(srcID)->getCoverCards();
			std::list<int>::iterator findIter = std::find(covers.begin(), covers.end(), cardID);
			if (findIter != covers.end()) {
				return stay ? setStateMoveOneCardNotToHand(srcID, DECK_COVER, dstID, DECK_BASIC_EFFECT, cardID, srcID, CAUSE_USE, true)
					: setStateMoveOneCardNotToHand(srcID, DECK_COVER, -1, DECK_DISCARD, cardID, srcID, CAUSE_USE, true);
			}
		}
		return stay ? setStateMoveOneCardNotToHand(srcID, DECK_HAND, dstID, DECK_BASIC_EFFECT, cardID, srcID, CAUSE_USE, true)
			        : setStateMoveOneCardNotToHand(srcID, DECK_HAND, -1, DECK_DISCARD, cardID, srcID, CAUSE_USE, true);			        
	}
	else{
		return GE_SUCCESS;
	}
}

int GameGrail::setStateCheckBasicEffect()
{
	PlayerEntity *player = getPlayerEntity(m_currentPlayerID);
	int weakenCardID = -1;
	int weakenSrcID = -1;
	int howMany = FengYin::WuXiShuFu_Effect(this, weakenSrcID);
	const bool suppressed = effectsSuppressed(m_currentPlayerID);
	if(!suppressed && player->checkBasicEffectByName(NAME_WEAKEN, &weakenCardID, &weakenSrcID) == GE_SUCCESS ){
		howMany += 3;				
	}
	if(howMany > 0){
		pushGameState(new StateWeaken(weakenSrcID, howMany));
		if (weakenCardID >= 0) setStateMoveOneCardNotToHand(m_currentPlayerID, DECK_BASIC_EFFECT, -1, DECK_DISCARD, weakenCardID, m_currentPlayerID, CAUSE_DEFAULT, true);
	}
	else
	{
		pushGameState(new StateBeforeAction);
		pushGameState(new StateBetweenWeakAndAction);
	}
	//中毒 push timeline3 states here based on basicEffect
	if (suppressed) return GE_SUCCESS;
	list<BasicEffect> basicEffects = player->getPrintedBasicEffects();
	for(list<BasicEffect>::iterator it = basicEffects.begin(); it!=basicEffects.end(); it++)
	{
		if(getCardByID(it->card)->getName() == NAME_POISON)
		{
			HARM poisonHarm;
			poisonHarm.type = HARM_MAGIC;
			poisonHarm.point = 1;
			poisonHarm.srcID = it->srcUser;
			poisonHarm.cause = CAUSE_POISON;

			setStateTimeline3(m_currentPlayerID, poisonHarm);
			setStateMoveOneCardNotToHand(m_currentPlayerID, DECK_BASIC_EFFECT, -1, DECK_DISCARD, it->card, m_currentPlayerID, CAUSE_DEFAULT, true);
		}
	}
	return GE_SUCCESS;
}

int GameGrail::setStateAttackAction(int cardID,int dstID,int srcID,bool realCard,int blade)
{
	if(isDualBlade(cardID)){blade=cardID;cardID=bladeAttackCard(blade,bladeElements(blade).front());}
	if(blade>=0){annivBladeAttack(this,srcID,dstID,cardID,blade);bladeUsedAs[blade-200]=cardID;}
	pushGameState(new StateAfterAttack(srcID));	
	setStateTimeline1(cardID, dstID, srcID, true);
	pushGameState(new StateBeforeAttack(dstID, srcID));	
	return setStateUseCard(blade>=0?blade:cardID,dstID,srcID,false,realCard);
}

int GameGrail::setStateReattack(int attackFromCard,int attackToCard,int attackFrom,int attacked,int attackTo,bool isActive,bool realCard,int blade)
{
	if(isDualBlade(attackToCard)){blade=attackToCard;attackToCard=bladeAttackCard(blade,bladeElements(blade).front());}
	if(blade>=0){annivBladeAttack(this,attacked,attackTo,attackToCard,blade);bladeUsedAs[blade-200]=attackToCard;}
	setStateTimeline1(attackToCard, attackTo, attacked, false);
	setStateTimeline2Miss(attackFromCard, attacked, attackFrom, isActive);	
	return setStateResponseCard(blade>=0?blade:attackToCard,attackTo,attacked,realCard);
}

int GameGrail::setStateAttackGiveUp(int cardID, int dstID, int srcID, HARM harm, bool isActive, bool checkSheild)
{
	PlayerEntity *player = getPlayerEntity(dstID);
	int shieldCardID = -1;
	if(checkSheild && !effectsSuppressed(dstID) &&
	   (GE_SUCCESS == player->checkBasicEffectByName(NAME_SHIELD, &shieldCardID) || 
	    GE_SUCCESS == player->checkBasicEffectByName(TIAN_SHI_ZHI_QIANG, &shieldCardID))){
		setStateTimeline2Miss(cardID, dstID, srcID, isActive);	
		return setStateMoveOneCardNotToHand(dstID, DECK_BASIC_EFFECT, -1, DECK_DISCARD, shieldCardID, dstID, CAUSE_DEFAULT, true);	
	}
	
	else{
		return setStateTimeline2Hit(cardID, dstID, srcID, harm, isActive);
	}
}

int GameGrail::setStateMissileGiveUp(int dstID, int srcID, int harmPoint)
{
	PlayerEntity *player = getPlayerEntity(dstID);
	int shieldCardID = -1;
	if(!effectsSuppressed(dstID) && (player->checkBasicEffectByName(NAME_SHIELD, &shieldCardID) == GE_SUCCESS || 
	   player->checkBasicEffectByName(TIAN_SHI_ZHI_QIANG, &shieldCardID) == GE_SUCCESS)){
		return setStateMoveOneCardNotToHand(dstID, DECK_BASIC_EFFECT, -1, DECK_DISCARD, shieldCardID, dstID, CAUSE_DEFAULT, true);	
	}	
	else{
		HARM harm;
		harm.type = HARM_MAGIC;
		harm.point = harmPoint;
		harm.srcID = srcID;
		harm.cause = CAUSE_MISSILE;
		return setStateTimeline3(dstID, harm);
	}
}

int GameGrail::setStateTimeline1(int cardID, int dstID, int srcID, bool isActive)
{
	CONTEXT_TIMELINE_1* con = new CONTEXT_TIMELINE_1;
	con->attack.cardID = cardID;
	con->attack.srcID = srcID;
	con->attack.dstID = dstID;
	con->attack.isActive = isActive;
	con->harm.srcID = srcID;
	con->harm.point = 2;
	con->harm.type = HARM_ATTACK;
	con->harm.cause = CAUSE_ATTACK;
	con->hitRate = RATE_NORMAL;

	// 暗灭
	if(getCardByID(cardID)->getElement() == ELEMENT_DARKNESS){
		con->hitRate = RATE_NOREATTACK;
	}

	pushGameState(new StateTimeline1(con));
	return GE_SUCCESS;
}

int GameGrail::setStateTimeline2Miss(int cardID, int dstID, int srcID, bool isActive)
{
	CONTEXT_TIMELINE_2_MISS* con = new CONTEXT_TIMELINE_2_MISS;
	con->cardID = cardID;
	con->srcID = srcID;
	con->dstID = dstID;
	con->isActive = isActive;
	pushGameState(new StateTimeline2Miss(con));
	return GE_SUCCESS;
}

int GameGrail::setStateTimeline2Hit(int cardID, int dstID, int srcID, HARM harm, bool isActive)
{
	HitMsg hit_msg;
	if (isActive)
		hit_msg.set_cmd_id(ACTION_ATTACK);
	else
		hit_msg.set_cmd_id(RESPOND_REPLY_ATTACK);
	hit_msg.set_hit(1);
	hit_msg.set_src_id(srcID);
	hit_msg.set_dst_id(dstID);
	sendMessage(-1, MSG_HIT, hit_msg);
	int color = getPlayerEntity(srcID)->getColor();
	GameInfo update_info;
	if (isActive)
	{
		gainTeamStones(srcID,1,0);
		if (color == RED)
			update_info.set_red_gem(m_teamArea->getGem(color));
		else
			update_info.set_blue_gem(m_teamArea->getGem(color));
	}
	else
	{
		gainTeamStones(srcID,0,1);
		if (color == RED)
			update_info.set_red_crystal(m_teamArea->getCrystal(color));
		else
			update_info.set_blue_crystal(m_teamArea->getCrystal(color));
	}
	sendMessage(-1, MSG_GAME, update_info);
	CONTEXT_TIMELINE_2_HIT *con = new CONTEXT_TIMELINE_2_HIT;
	con->attack.cardID = cardID;
	con->attack.dstID = dstID;
	con->attack.srcID = srcID;
	con->attack.isActive = isActive;
	con->harm = harm;
	pushGameState(new StateTimeline2Hit(con));
	return GE_SUCCESS;
}

int GameGrail::setStateTimeline3(int dstID, HARM harm)
{
	CONTEXT_TIMELINE_3 *con = new CONTEXT_TIMELINE_3;
	con->harm = harm;
	con->dstID = dstID;
	
	pushGameState(new StateTimeline3(con));
	return GE_SUCCESS;
}
 //灵魂术士-->【灵魂链接】  added by Tony
int GameGrail::setStateTimeline6(int dstID, HARM harm)
{
	CONTEXT_TIMELINE_6 *con = new CONTEXT_TIMELINE_6;
	con->harm = harm;
	con->dstID = dstID;
	
	pushGameState(new StateTimeline6(con));
	return GE_SUCCESS;
}

int GameGrail::setStateStartLoseMorale(int howMany, int dstID, HARM harm,vector<int> toDiscard)
{
	if(howMany>0){
		CONTEXT_LOSE_MORALE *con = new CONTEXT_LOSE_MORALE;
		con->dstID = dstID;
		con->harm = harm;
		con->howMany = howMany;
		con->toDiscard = toDiscard;
		pushGameState(new StateBeforeLoseMorale(con));
	}
	return GE_SUCCESS;
}

int GameGrail::setStateCheckTurnEnd()
{
	PlayerEntity *player = getPlayerEntity(m_currentPlayerID);

	if(player->hasAdditionalAction())
	{
		pushGameState(new StateAdditionalAction(m_currentPlayerID));
	}
	else
	{
		pushGameState(new StateTurnEnd);
	}
	return GE_SUCCESS;
}

PlayerEntity* GameGrail::getPlayerEntity(int playerID)
{
	if(playerID < 0 || playerID > m_maxPlayers){
		ztLoggerWrite(ZONE, e_Error, "[Table %d] Invalid PlayerID: %d", m_gameId, playerID);
		throw GE_INVALID_PLAYERID;
	}
	return m_playerEntities[playerID]; 
}

PlayerEntity* GameGrail::getNextPlayerEntity(PlayerEntity* current, int iterator, int step)
{
	PlayerEntity* next;
	if (iterator == 0) {
		next = getPlayerEntity(m_currentPlayerID);
	}
	else if(!current){
		next = getPlayerEntity(m_currentPlayerID);
		for (int i = 0; i < iterator; i++) {
			next = next->getPost();
		}		
	}
	else {
		next = current->getPost();
	}
	ztLoggerWrite(ZONE, e_Information, "[Table %d] playerId: %d, name: %s, PlayerEntity: %s, iterator: %d, step: %d", 
		m_gameId, next->getID(), next->getName().c_str(), next->type(), iterator, step);
	return next;
}

SinglePlayerInfo* GameGrail::getPlayerInfo(int id)
{
	for (int i = 0; i < m_maxPlayers; i++) {
		SinglePlayerInfo* player = (SinglePlayerInfo*)&(room_info.player_infos(i));
		if (player->id() == id)
			return player;
	}
	throw GE_INVALID_PLAYERID;
}

GameGrailPlayerContext* GameGrail::getPlayerContext(int id)
{
	PlayerContextList::iterator it = m_playerContexts.find(id);
	if (it != m_playerContexts.end()) {
		return it->second;
	}
	throw GE_INVALID_PLAYERID;
}

int GameGrail::playerEnterIntoTable(string userId, string nickname, int &playerId)
{
	playerId = GUEST;
	for(PlayerContextList::iterator it = m_playerContexts.begin(); it != m_playerContexts.end(); it++)
	{
		if(it->second->getUserId() == userId)
		{
			playerId = it->first;
			it->second->setConnected(true);
			return GE_SUCCESS;
		}
	}
	int availableID;
	for(availableID = 0; !playing && availableID<m_maxPlayers; availableID++)
	{
		GameGrailPlayerContext *player = m_playerContexts[availableID];
		if(!player->isConnected())
		{
			player->setUserId(userId);
			player->setName(nickname);
			playerId = availableID;
			player->setConnected(true);
			return GE_SUCCESS;
		}
	}

	return GE_PLAYER_FULL;	
}

int GameGrail::guestEnterIntoTable(string userId)
{
	//FIXME: limit guset number
	m_guestList.push_back(userId);
	return GE_SUCCESS;
}

int GameGrail::setStateRoleStrategy()
{
	switch (m_roleStrategy)
	{
	case ROLE_STRATEGY_RANDOM:	
		pushGameState(new StateRoleStrategyRandom);
		break;
	case ROLE_STRATEGY_31:
		pushGameState(new StateRoleStrategy31);
		break;
	case ROLE_STRATEGY_ANY:
		pushGameState(new StateRoleStrategyAny);
		break;
	case ROLE_STRATEGY_BP:
		pushGameState(new StateRoleStrategyBP);
		break;
	case ROLE_STRATEGY_CM:
		pushGameState(new StateRoleStrategyCM);
		pushGameState(new StateLeaderElection);
		break;
	default:
		return GE_INVALID_ARGUMENT;
	}
	return GE_SUCCESS;
}

int GameGrail::setStateCurrentPlayer(int playerID)
{
	if(playerID<0 || playerID>m_maxPlayers){
		return GE_INVALID_ARGUMENT;
	}
	PlayerEntity *player = getPlayerEntity(playerID);
	if(!player){
		return GE_INVALID_ARGUMENT;
	}
	m_currentPlayerID = playerID;
	if(m_currentPlayerID == m_firstPlayerID)
		m_roundId++;
	player->clearAdditionalAction();

	network::TurnBegin turn_begin;
	turn_begin.set_id(m_currentPlayerID);
	turn_begin.set_round(m_roundId);

	sendMessage(-1, network::MSG_TURN_BEGIN, turn_begin);
	pushGameState(new StateBeforeTurnBegin);
	return GE_SUCCESS;
}

Deck* GameGrail::initRoles()
{
	Deck *roles;
	roles = new Deck(sizeof(SUMMON)/sizeof(int));
	roles->push(sizeof(BASIC_ROLE)/sizeof(int), BASIC_ROLE);
	if(m_spMoDao){
		roles->push(sizeof(SP_MO_DAO)/sizeof(int), SP_MO_DAO);
	}
	else{
		roles->push(sizeof(MO_DAO)/sizeof(int), MO_DAO);
	}
	if(m_firstExtension){
		roles->push(sizeof(FIRST_EXT)/sizeof(int), FIRST_EXT);
	}
	if(m_secondExtension){
		roles->push(sizeof(SECOND_EXT)/sizeof(int), SECOND_EXT);
	}
	roles->randomize();
	return roles;
}

void GameGrail::initPlayerEntities()
{
	int pre;
	int id;
	int post;
	int color;
	int roleID;

	SinglePlayerInfo* player_it;
	int position2id[8];

	for(int i = 0; i < m_maxPlayers; i++){
		player_it = (SinglePlayerInfo*)&(room_info.player_infos().Get(i));
		id = player_it->id();
		roleID = player_it->role_id();
		color = player_it->team();
		m_playerEntities[id] = createRole(id, roleID, color);
		m_playerEntities[id]->setRoleID(roleID);
		position2id[i] = id;
	}
	for(int i = 1; i < m_maxPlayers-1; i++){
		id = position2id[i];
		post = position2id[i+1];
		pre = position2id[i-1];
		m_playerEntities[id]->setPost(m_playerEntities[post]);
		m_playerEntities[id]->setPre(m_playerEntities[pre]);
	}
	post = position2id[0];
	id = position2id[m_maxPlayers-1];
	pre = position2id[m_maxPlayers-2];
	m_playerEntities[id]->setPost(m_playerEntities[post]);
	m_playerEntities[id]->setPre(m_playerEntities[pre]);

	post = position2id[1];
	id = position2id[0];
	pre = position2id[m_maxPlayers-1];
	m_playerEntities[id]->setPost(m_playerEntities[post]);
	m_playerEntities[id]->setPre(m_playerEntities[pre]);
	m_firstPlayerID = position2id[0];
	if (m_seatMode == SEAT_MODE_RANDOM) {
		vector<int> redPlayers;
		for (int seat = 0; seat < m_maxPlayers; ++seat) {
			const auto& player = room_info.player_infos().Get(seat);
			if (player.team() == RED)
				redPlayers.push_back(player.id());
		}
		m_firstPlayerID = redPlayers[rand() % redPlayers.size()];
	}
	m_currentPlayerID = m_firstPlayerID;
	roleInited = true;
}

void GameGrail::onPlayerEnter(int playerId)
{
	//StateWaitForEnter
	if(!playing)
	{
		GameInfo game_info;
		Coder::roomInfo(m_playerContexts, teamA, teamB, game_info);
		sendMessageExcept(playerId, MSG_GAME, game_info);

		game_info.set_room_id(m_gameId);
		game_info.set_player_id(playerId);
		sendMessage(playerId, MSG_GAME, game_info);
	}
	//StateSeatArrange
	else if (!roleInited) {
		GameInfo game_info = room_info;
		game_info.set_player_id(playerId);
		sendMessage(playerId, MSG_GAME, game_info);

	}
	//StateGameStart
	else {		
		Gossip gossip;		
		Coder::noticeMsg("玩家" + std::to_string(playerId) + "回来了", gossip);
		sendMessageExcept(playerId, MSG_GOSSIP, gossip);
		GameInfo whosback;
		SinglePlayerInfo *player;
		player = whosback.add_player_infos();
		player->set_id(playerId);
		player->set_online(true);
		sendMessageExcept(playerId, MSG_GAME, whosback);

		GameInfo game_info;
		toProtoAs(playerId, game_info);
		sendMessage(playerId, MSG_GAME, game_info);

	}
}

void GameGrail::onGuestEnter(string userId)
{
	if(roleInited)
	{
		GameInfo game_info;
		toProtoAs(GUEST, game_info);
		game_info.set_room_id(m_gameId);
		
	}
	else if (playing) {
		GameInfo game_info = room_info;
		game_info.set_player_id(GUEST);
	}
	else{
		GameInfo game_info;
		Coder::roomInfo(m_playerContexts, teamA, teamB, game_info);
		game_info.set_room_id(m_gameId);
		game_info.set_player_id(GUEST);
	}
}

void GameGrail::onUserLeave(string userID)
{
	m_guestList.remove(userID);

	for(PlayerContextList::iterator it = m_playerContexts.begin(); it != m_playerContexts.end(); it++)
	{
		GameGrailPlayerContext* context = it->second;
		if(context->getUserId() == userID)
		{
			context->setConnected(false);
			if(!playing){
				context->setUserId("");
				context->setReady(false);
				teamA.remove(it->first);
				teamB.remove(it->first);
			}
			else if(roleInited){

			}
			Error error;
			Coder::errorMsg(GE_DISCONNECTED, it->first, error);
			sendMessage(-1, MSG_ERROR, error);	

			break;
		}
	}
}

void GameGrail::toProtoAs(int playerId, GameInfo& game_info)
{
	game_info.set_room_id(m_gameId);
	game_info.set_blue_crystal(m_teamArea->getCrystal(0));
	game_info.set_blue_gem(m_teamArea->getGem(0));
	game_info.set_blue_grail(m_teamArea->getCup(0));
	game_info.set_blue_morale(m_teamArea->getMorale(0));

	game_info.set_red_crystal(m_teamArea->getCrystal(1));
	game_info.set_red_gem(m_teamArea->getGem(1));
	game_info.set_red_grail(m_teamArea->getCup(1));
	game_info.set_red_morale(m_teamArea->getMorale(1));

	game_info.set_pile(pile->get_size());
	game_info.set_discard(discard->get_size());
	game_info.set_is_started(true);
	game_info.set_player_id(playerId);

	for(int i = 0; i < room_info.player_infos_size(); i++)
	{
		SinglePlayerInfo* player_info = game_info.add_player_infos();
		//按座次顺序
		int id = room_info.player_infos(i).id();
		PlayerEntity* player = getPlayerEntity(id);
		if (!player)
			continue;
		player->toProto(player_info);
		player_info->set_online(m_playerContexts[id]->isConnected());
		player_info->set_nickname(m_playerContexts[id]->getName());
		player_info->set_leader(room_info.player_infos(i).leader());
		if(id == playerId){
			list <int> hands = player->getHandCards();
			for(list<int>::iterator it = hands.begin(); it != hands.end(); it++){
				player_info->add_hands(*it);
			}
			list <int> covers = player->getCoverCards();
			for(list<int>::iterator it = covers.begin(); it != covers.end(); it++){
				player_info->add_covereds(*it);
			}
		}
	}

}

