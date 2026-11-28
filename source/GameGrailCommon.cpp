#include "GameGrailCommon.h"
CardEntity* cardList[CARDSUM];
ELogLevel logLevel;

CardEntity* getCardByID(int id)
{
    if(id>=0 && id<CARDSUM)
        return cardList[id];
    if (id >= CARDSUM && id < CARDSUM + 42) {
        static auto cards = [] {
            std::vector<CardEntity> cards;
            const int names[] = {6,7,8,9,10,12,11};
            for (int property = 0; property <= PROPERTY_HOLY; ++property)
                for (int element = ELEMENT_WIND; element <= ELEMENT_DARKNESS; ++element)
                    cards.emplace_back(std::to_string(virtualAttack(element,property)) + "\t1\t" +
                        std::to_string(element) + "\t" + std::to_string(property) + "\t" +
                        std::to_string(names[element-1]) + "\t0");
            return cards;
        }();
        return &cards[id-CARDSUM];
    }
    static CardEntity chronicle("192\t1\t4\t3\t9\t0");
    static CardEntity magicBlade("200\t1\t2\t1\t7\t0");
    static CardEntity otherBlade("201\t1\t1\t1\t6\t0");
    if(id==192) return &chronicle;
    if(id==200) return &magicBlade;
    if(id==201) return &otherBlade;
	ztLoggerWrite(ZONE, e_Error, "Card: %d Requested out of Rank!", id);
	throw GE_INVALID_CARDID;
}

bool isValidRoleID(int roleID)
{
	for(int i = 0; i < sizeof(SUMMON)/sizeof(int); i++){
		if(SUMMON[i] == roleID)
			return true;
	}
	return false;
}
