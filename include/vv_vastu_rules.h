/* Placement rules of three Vastu texts, kept apart from the geometry.
 *
 * Each row restates one rule in our own words and cites its text, chapter
 * and verses. The texts are never merged, ranked or scored. These are
 * traditional statements, not findings or predictions. Rules tied to caste
 * are left out. See docs/VASTU_RULES.md for editions and what is missing. */
#ifndef VV_VASTU_RULES_H
#define VV_VASTU_RULES_H
#include "vv_vastu.h"

enum vv_vastu_text {
    VV_VASTU_ANY_TEXT, VV_VASTU_BRIHAT_SAMHITA, VV_VASTU_MAYAMATA, VV_VASTU_MANASARA
};
enum vv_vastu_subject {
    VV_VASTU_ANY_SUBJECT, VV_VASTU_ENTRANCE, VV_VASTU_SHRINE, VV_VASTU_KITCHEN,
    VV_VASTU_DINING, VV_VASTU_UTENSILS, VV_VASTU_STORE, VV_VASTU_WATER,
    VV_VASTU_WATER_STORE, VV_VASTU_MATERNITY, VV_VASTU_MILLSTONE, VV_VASTU_GRINDSTONE,
    VV_VASTU_HEARTH, VV_VASTU_MORTAR,
    VV_VASTU_EXTENSION, VV_VASTU_TREE_PLAKSHA, VV_VASTU_TREE_BANYAN,
    VV_VASTU_TREE_UDUMBARA, VV_VASTU_TREE_ASHVATTHA
};
enum vv_vastu_place_kind {
    VV_VASTU_AT_ANY,
    VV_VASTU_AT_DIRECTION, /* enum vv_vastu_direction */
    VV_VASTU_AT_PADA,      /* enum vv_vastu_pada: the border of the 81 squares */
    VV_VASTU_AT_INNER      /* enum vv_vastu_inner: reported by name, not located */
};
/* The 32 border squares clockwise from the north-east corner, as listed in
 * Brihat Samhita 52.43-45. Eight start on each side: E 1, S 9, W 17, N 25. */
enum vv_vastu_pada {
    VV_VASTU_PADA_NONE, VV_VASTU_PADA_SHIKHIN, VV_VASTU_PADA_PARJANYA,
    VV_VASTU_PADA_JAYANTA, VV_VASTU_PADA_INDRA, VV_VASTU_PADA_SURYA, VV_VASTU_PADA_SATYA,
    VV_VASTU_PADA_BHRISHA, VV_VASTU_PADA_ANTARIKSHA, VV_VASTU_PADA_ANILA,
    VV_VASTU_PADA_PUSHAN, VV_VASTU_PADA_VITATHA, VV_VASTU_PADA_GRIHAKSHATA,
    VV_VASTU_PADA_YAMA, VV_VASTU_PADA_GANDHARVA, VV_VASTU_PADA_BHRINGARAJA,
    VV_VASTU_PADA_MRIGA, VV_VASTU_PADA_PITRI, VV_VASTU_PADA_DAUVARIKA,
    VV_VASTU_PADA_SUGRIVA, VV_VASTU_PADA_PUSHPADANTA, VV_VASTU_PADA_VARUNA,
    VV_VASTU_PADA_ASURA, VV_VASTU_PADA_SHOSHA, VV_VASTU_PADA_PAPAYAKSHMAN,
    VV_VASTU_PADA_ROGA, VV_VASTU_PADA_AHI, VV_VASTU_PADA_MUKHYA, VV_VASTU_PADA_BHALLATA,
    VV_VASTU_PADA_SOMA, VV_VASTU_PADA_BHUJAGA, VV_VASTU_PADA_ADITI, VV_VASTU_PADA_DITI
};
enum vv_vastu_inner {
    VV_VASTU_INNER_NONE, VV_VASTU_INNER_APAVATSA, VV_VASTU_INNER_SAVITRA,
    VV_VASTU_INNER_SAVINDRA, VV_VASTU_INNER_MAHIDHARA
};
enum vv_vastu_effect {
    VV_VASTU_PRESCRIBED = 1, /* the text places it here and states no result */
    VV_VASTU_FAVOURABLE,     /* the text states a good result */
    VV_VASTU_UNFAVOURABLE,   /* the text states a bad result */
    VV_VASTU_UNGRADED        /* stated by the text; we do not grade it */
};

typedef struct {
    int text, chapter, verse_from, verse_to;
    int subject, place_kind, place, effect;
    const char *hindi, *english;
} vv_vastu_rule;

typedef struct {
    const char *title, *basis;
    int original_checked; /* 1: read in Sanskrit; 0: some or all from translations */
} vv_vastu_source;

/* Null past the end, so a loop over the index visits every rule. */
static inline const vv_vastu_rule *vv_vastu_rule_at(size_t index) {
    static const vv_vastu_rule rules[] = {
        {VV_VASTU_BRIHAT_SAMHITA, 52, 116, 116, VV_VASTU_SHRINE, VV_VASTU_AT_DIRECTION, VV_VASTU_NE, VV_VASTU_PRESCRIBED,
         "देवगृह ईशान में",
         "shrine in the north-east"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 116, 116, VV_VASTU_KITCHEN, VV_VASTU_AT_DIRECTION, VV_VASTU_SE, VV_VASTU_PRESCRIBED,
         "रसोई आग्नेय में",
         "kitchen in the south-east"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 116, 116, VV_VASTU_UTENSILS, VV_VASTU_AT_DIRECTION, VV_VASTU_SW, VV_VASTU_PRESCRIBED,
         "बर्तन और गृह-सामग्री नैऋत्य में",
         "vessels and household goods in the south-west"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 116, 116, VV_VASTU_STORE, VV_VASTU_AT_DIRECTION, VV_VASTU_NW, VV_VASTU_PRESCRIBED,
         "धन और धान्य वायव्य में",
         "money and grain in the north-west"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 117, 117, VV_VASTU_WATER, VV_VASTU_AT_DIRECTION, VV_VASTU_E, VV_VASTU_UNFAVOURABLE,
         "पुत्र-हानि",
         "loss of sons"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 117, 117, VV_VASTU_WATER, VV_VASTU_AT_DIRECTION, VV_VASTU_SE, VV_VASTU_UNFAVOURABLE,
         "अग्नि का भय",
         "danger from fire"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 117, 117, VV_VASTU_WATER, VV_VASTU_AT_DIRECTION, VV_VASTU_S, VV_VASTU_UNFAVOURABLE,
         "शत्रु का भय",
         "danger from enemies"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 117, 117, VV_VASTU_WATER, VV_VASTU_AT_DIRECTION, VV_VASTU_SW, VV_VASTU_UNFAVOURABLE,
         "स्त्रियों में कलह",
         "quarrels among women"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 117, 117, VV_VASTU_WATER, VV_VASTU_AT_DIRECTION, VV_VASTU_W, VV_VASTU_UNFAVOURABLE,
         "स्त्री-दोष",
         "faults in the women"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 117, 117, VV_VASTU_WATER, VV_VASTU_AT_DIRECTION, VV_VASTU_NW, VV_VASTU_UNFAVOURABLE,
         "निर्धनता",
         "poverty"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 117, 117, VV_VASTU_WATER, VV_VASTU_AT_DIRECTION, VV_VASTU_N, VV_VASTU_FAVOURABLE,
         "धन-वृद्धि",
         "growth of wealth"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 117, 117, VV_VASTU_WATER, VV_VASTU_AT_DIRECTION, VV_VASTU_NE, VV_VASTU_FAVOURABLE,
         "संतान-वृद्धि",
         "growth of offspring"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 114, 115, VV_VASTU_EXTENSION, VV_VASTU_AT_DIRECTION, VV_VASTU_E, VV_VASTU_UNFAVOURABLE,
         "मित्रों से वैर",
         "enmity with friends"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 114, 115, VV_VASTU_EXTENSION, VV_VASTU_AT_DIRECTION, VV_VASTU_S, VV_VASTU_UNFAVOURABLE,
         "मृत्यु का भय",
         "fear of death"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 114, 115, VV_VASTU_EXTENSION, VV_VASTU_AT_DIRECTION, VV_VASTU_W, VV_VASTU_UNFAVOURABLE,
         "धन-नाश",
         "loss of wealth"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 114, 115, VV_VASTU_EXTENSION, VV_VASTU_AT_DIRECTION, VV_VASTU_N, VV_VASTU_UNFAVOURABLE,
         "मन का संताप",
         "distress of mind"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 83, 83, VV_VASTU_TREE_PLAKSHA, VV_VASTU_AT_DIRECTION, VV_VASTU_S, VV_VASTU_UNFAVOURABLE,
         "इस दिशा में अशुभ",
         "inauspicious on this side"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 83, 83, VV_VASTU_TREE_PLAKSHA, VV_VASTU_AT_DIRECTION, VV_VASTU_N, VV_VASTU_FAVOURABLE,
         "इस दिशा में प्रशस्त",
         "commended on this side"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 83, 83, VV_VASTU_TREE_BANYAN, VV_VASTU_AT_DIRECTION, VV_VASTU_W, VV_VASTU_UNFAVOURABLE,
         "इस दिशा में अशुभ",
         "inauspicious on this side"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 83, 83, VV_VASTU_TREE_BANYAN, VV_VASTU_AT_DIRECTION, VV_VASTU_E, VV_VASTU_FAVOURABLE,
         "इस दिशा में प्रशस्त",
         "commended on this side"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 83, 83, VV_VASTU_TREE_UDUMBARA, VV_VASTU_AT_DIRECTION, VV_VASTU_N, VV_VASTU_UNFAVOURABLE,
         "इस दिशा में अशुभ",
         "inauspicious on this side"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 83, 83, VV_VASTU_TREE_UDUMBARA, VV_VASTU_AT_DIRECTION, VV_VASTU_S, VV_VASTU_FAVOURABLE,
         "इस दिशा में प्रशस्त",
         "commended on this side"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 83, 83, VV_VASTU_TREE_ASHVATTHA, VV_VASTU_AT_DIRECTION, VV_VASTU_E, VV_VASTU_UNFAVOURABLE,
         "इस दिशा में अशुभ",
         "inauspicious on this side"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 83, 83, VV_VASTU_TREE_ASHVATTHA, VV_VASTU_AT_DIRECTION, VV_VASTU_W, VV_VASTU_FAVOURABLE,
         "इस दिशा में प्रशस्त",
         "commended on this side"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 70, 70, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 1, VV_VASTU_UNFAVOURABLE,
         "वायु या अग्नि का भय (पाठभेद)",
         "danger from wind, or fire in the variant reading"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 70, 70, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 2, VV_VASTU_UNGRADED,
         "कन्या-जन्म",
         "birth of daughters"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 70, 70, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 3, VV_VASTU_FAVOURABLE,
         "प्रचुर धन",
         "ample wealth"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 70, 70, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 4, VV_VASTU_FAVOURABLE,
         "राजा की प्रीति",
         "favour of the king"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 70, 70, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 5, VV_VASTU_UNFAVOURABLE,
         "क्रोध",
         "anger"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 70, 70, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 6, VV_VASTU_UNFAVOURABLE,
         "असत्य",
         "untruth"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 70, 70, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 7, VV_VASTU_UNFAVOURABLE,
         "क्रूरता",
         "cruelty"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 70, 70, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 8, VV_VASTU_UNFAVOURABLE,
         "चोरी",
         "theft"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 71, 71, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 9, VV_VASTU_UNFAVOURABLE,
         "अल्प संतान",
         "few children"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 71, 71, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 10, VV_VASTU_UNFAVOURABLE,
         "दासता",
         "servitude"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 71, 71, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 11, VV_VASTU_UNFAVOURABLE,
         "नीचता",
         "lowness"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 71, 71, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 12, VV_VASTU_FAVOURABLE,
         "अन्न, पेय और संतान की वृद्धि",
         "increase of food, drink and children"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 71, 71, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 13, VV_VASTU_UNFAVOURABLE,
         "उग्रता",
         "fierceness"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 71, 71, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 14, VV_VASTU_UNFAVOURABLE,
         "कृतघ्नता",
         "ingratitude"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 71, 71, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 15, VV_VASTU_UNFAVOURABLE,
         "निर्धनता",
         "poverty"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 71, 71, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 16, VV_VASTU_UNFAVOURABLE,
         "संतान और बल का नाश",
         "loss of children and strength"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 72, 72, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 17, VV_VASTU_UNFAVOURABLE,
         "संतान को पीड़ा",
         "suffering of children"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 72, 72, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 18, VV_VASTU_UNFAVOURABLE,
         "शत्रु-वृद्धि",
         "increase of enemies"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 72, 72, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 19, VV_VASTU_UNFAVOURABLE,
         "संतान और धन की प्राप्ति नहीं (पाठभेद है)",
         "no gain of children or wealth; a variant reading exists"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 72, 72, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 20, VV_VASTU_FAVOURABLE,
         "संतान, धन और सफलता",
         "children, wealth and success"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 72, 72, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 21, VV_VASTU_FAVOURABLE,
         "धन-संपत्ति",
         "wealth"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 72, 72, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 22, VV_VASTU_UNFAVOURABLE,
         "राजा का भय",
         "fear of the king"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 72, 72, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 23, VV_VASTU_UNFAVOURABLE,
         "धन-क्षय",
         "loss of wealth"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 72, 72, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 24, VV_VASTU_UNFAVOURABLE,
         "रोग",
         "disease"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 73, 73, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 25, VV_VASTU_UNFAVOURABLE,
         "वध और बंधन",
         "death and bondage"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 73, 73, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 26, VV_VASTU_UNFAVOURABLE,
         "शत्रु-वृद्धि",
         "increase of enemies"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 73, 73, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 27, VV_VASTU_FAVOURABLE,
         "संतान और धन का लाभ",
         "gain of children and wealth"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 73, 73, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 28, VV_VASTU_FAVOURABLE,
         "समस्त गुणों की संपदा",
         "every good quality"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 73, 73, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 29, VV_VASTU_FAVOURABLE,
         "पुत्र और धन की प्राप्ति",
         "gain of sons and wealth"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 73, 73, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 30, VV_VASTU_UNFAVOURABLE,
         "पुत्र से वैर",
         "enmity with a son"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 73, 73, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 31, VV_VASTU_UNFAVOURABLE,
         "स्त्री-दोष",
         "faults in the women"},
        {VV_VASTU_BRIHAT_SAMHITA, 52, 73, 73, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, 32, VV_VASTU_UNFAVOURABLE,
         "निर्धनता",
         "poverty"},
        {VV_VASTU_MAYAMATA, 27, 132, 132, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, VV_VASTU_PADA_INDRA, VV_VASTU_PRESCRIBED,
         "मुख्य द्वार महेन्द्र के पद पर",
         "main entrance on the square of Mahendra"},
        {VV_VASTU_MAYAMATA, 27, 132, 132, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, VV_VASTU_PADA_GRIHAKSHATA, VV_VASTU_PRESCRIBED,
         "मुख्य द्वार राक्षस (गृहक्षत) के पद पर",
         "main entrance on the square of Rakshasa (Grihakshata)"},
        {VV_VASTU_MAYAMATA, 27, 132, 132, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, VV_VASTU_PADA_PUSHPADANTA, VV_VASTU_PRESCRIBED,
         "मुख्य द्वार पुष्पदन्त के पद पर",
         "main entrance on the square of Pushpadanta"},
        {VV_VASTU_MAYAMATA, 27, 132, 132, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, VV_VASTU_PADA_BHALLATA, VV_VASTU_PRESCRIBED,
         "मुख्य द्वार भल्लाट के पद पर",
         "main entrance on the square of Bhallata"},
        {VV_VASTU_MAYAMATA, 27, 114, 118, VV_VASTU_KITCHEN, VV_VASTU_AT_INNER, VV_VASTU_INNER_SAVITRA, VV_VASTU_PRESCRIBED,
         "रसोई सवित्र से अन्तरिक्ष तक",
         "kitchen from Savitra to Antariksha"},
        {VV_VASTU_MAYAMATA, 27, 114, 118, VV_VASTU_KITCHEN, VV_VASTU_AT_PADA, VV_VASTU_PADA_ANTARIKSHA, VV_VASTU_PRESCRIBED,
         "रसोई सवित्र से अन्तरिक्ष तक",
         "kitchen from Savitra to Antariksha"},
        {VV_VASTU_MAYAMATA, 27, 114, 118, VV_VASTU_DINING, VV_VASTU_AT_PADA, VV_VASTU_PADA_VITATHA, VV_VASTU_PRESCRIBED,
         "भोजन-स्थान वितथ, पूषा और सविन्द्र पर",
         "dining on Vitatha, Pushan and Savindra"},
        {VV_VASTU_MAYAMATA, 27, 114, 118, VV_VASTU_DINING, VV_VASTU_AT_PADA, VV_VASTU_PADA_PUSHAN, VV_VASTU_PRESCRIBED,
         "भोजन-स्थान वितथ, पूषा और सविन्द्र पर",
         "dining on Vitatha, Pushan and Savindra"},
        {VV_VASTU_MAYAMATA, 27, 114, 118, VV_VASTU_DINING, VV_VASTU_AT_INNER, VV_VASTU_INNER_SAVINDRA, VV_VASTU_PRESCRIBED,
         "भोजन-स्थान वितथ, पूषा और सविन्द्र पर",
         "dining on Vitatha, Pushan and Savindra"},
        {VV_VASTU_MAYAMATA, 27, 105, 108, VV_VASTU_WATER_STORE, VV_VASTU_AT_INNER, VV_VASTU_INNER_APAVATSA, VV_VASTU_PRESCRIBED,
         "जल-भंडार आपवत्स पर",
         "water store on Apavatsa"},
        {VV_VASTU_MAYAMATA, 27, 105, 108, VV_VASTU_MATERNITY, VV_VASTU_AT_PADA, VV_VASTU_PADA_SUGRIVA, VV_VASTU_PRESCRIBED,
         "सूतिका-गृह सुग्रीव और पुष्पदन्त पर",
         "maternity room on Sugriva and Pushpadanta"},
        {VV_VASTU_MAYAMATA, 27, 105, 108, VV_VASTU_MATERNITY, VV_VASTU_AT_PADA, VV_VASTU_PADA_PUSHPADANTA, VV_VASTU_PRESCRIBED,
         "सूतिका-गृह सुग्रीव और पुष्पदन्त पर",
         "maternity room on Sugriva and Pushpadanta"},
        {VV_VASTU_MAYAMATA, 27, 105, 108, VV_VASTU_MILLSTONE, VV_VASTU_AT_PADA, VV_VASTU_PADA_INDRA, VV_VASTU_PRESCRIBED,
         "चक्की महेन्द्र पर",
         "millstone on Mahendra"},
        {VV_VASTU_MAYAMATA, 27, 105, 108, VV_VASTU_GRINDSTONE, VV_VASTU_AT_INNER, VV_VASTU_INNER_MAHIDHARA, VV_VASTU_PRESCRIBED,
         "सिल महीधर पर",
         "grinding stone on Mahidhara"},
        {VV_VASTU_MAYAMATA, 27, 100, 100, VV_VASTU_HEARTH, VV_VASTU_AT_PADA, VV_VASTU_PADA_ANTARIKSHA, VV_VASTU_PRESCRIBED,
         "चूल्हा अन्तरिक्ष पर",
         "hearth on Antariksha"},
        {VV_VASTU_MAYAMATA, 27, 100, 100, VV_VASTU_MORTAR, VV_VASTU_AT_PADA, VV_VASTU_PADA_SATYA, VV_VASTU_PRESCRIBED,
         "ओखली सत्य पर",
         "mortar on Satya"},
        {VV_VASTU_MANASARA, 38, 15, 17, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, VV_VASTU_PADA_INDRA, VV_VASTU_PRESCRIBED,
         "मुख्य द्वार: पूर्व में महेन्द्र भाग",
         "main door: east, at the Mahendra part"},
        {VV_VASTU_MANASARA, 38, 20, 21, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, VV_VASTU_PADA_GRIHAKSHATA, VV_VASTU_PRESCRIBED,
         "मुख्य द्वार: दक्षिण में गृहक्षत भाग",
         "main door: south, at the Grihakshata part"},
        {VV_VASTU_MANASARA, 38, 24, 25, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, VV_VASTU_PADA_PUSHPADANTA, VV_VASTU_PRESCRIBED,
         "मुख्य द्वार: पश्चिम में पुष्पदन्त भाग",
         "main door: west, at the Pushpadanta part"},
        {VV_VASTU_MANASARA, 38, 29, 30, VV_VASTU_ENTRANCE, VV_VASTU_AT_PADA, VV_VASTU_PADA_BHALLATA, VV_VASTU_PRESCRIBED,
         "मुख्य द्वार: उत्तर में भल्लाट भाग",
         "main door: north, at the Bhallata part"}
    };
    return index < sizeof rules / sizeof rules[0] ? &rules[index] : NULL;
}

/* Next matching rule from *cursor on, which is moved past it; start at 0.
 * Zero for text, subject or place_kind matches any. `place` needs a kind. */
static inline const vv_vastu_rule *vv_vastu_rule_next(size_t *cursor, int text, int subject,
                                                      int place_kind, int place) {
    const vv_vastu_rule *rule;
    if (!cursor || (place && !place_kind)) return NULL;
    while ((rule = vv_vastu_rule_at(*cursor)) != NULL) {
        ++*cursor;
        if ((!text || rule->text == text) && (!subject || rule->subject == subject) &&
            (!place_kind || rule->place_kind == place_kind) && (!place || rule->place == place))
            return rule;
    }
    return NULL;
}

static inline const vv_vastu_source *vv_vastu_source_of(int text) {
    static const vv_vastu_source sources[] = {
        {"Brihat Samhita",
         "A. V. Tripathi edition, e-text by M. Yano and M. Sugita, version 4.3 (GRETIL)", 1},
        {"Mayamata", "chapter 27 in an uncredited Hindi rendering, partly compared with the 1919 text", 0},
        {"Manasara", "P. K. Acharya's English translation, 1933", 0}};
    return text < 1 || text > 3 ? NULL : &sources[text - 1];
}

static inline const char *vv_vastu_pada_name(int pada) {
    static const char *const names[] = {
        "Shikhin", "Parjanya", "Jayanta", "Indra (Mahendra)", "Surya", "Satya", "Bhrisha",
        "Antariksha", "Anila", "Pushan", "Vitatha", "Brihatkshata (Grihakshata)", "Yama",
        "Gandharva", "Bhringaraja", "Mriga", "Pitri", "Dauvarika", "Sugriva",
        "Kusumadanta (Pushpadanta)", "Varuna", "Asura", "Shosha", "Papayakshman", "Roga",
        "Ahi", "Mukhya", "Bhallata", "Soma", "Bhujaga", "Aditi", "Diti"};
    return pada < 1 || pada > 32 ? NULL : names[pada - 1];
}

typedef struct {
    int side;        /* N, E, S or W: the way the wall faces */
    int square;      /* 1 to 9 clockwise along the wall, at the door's middle */
    int pada;        /* enum vv_vastu_pada of that square */
    int first, last; /* squares the two jambs reach; they differ if it spans */
    int has_rule;    /* 0 on square 9, a corner listed under the next side */
} vv_vastu_door_pada;

/* Square of a door on the 81-square plan. The building must be a rectangle
 * whose walls face N, E, S and W (each within its 45-degree sector); any
 * other outline gives VV_VASTU_BAD_OUTLINE. A door on a line between two
 * squares counts in the clockwise one. */
static inline enum vv_vastu_status vv_vastu_locate_door_pada(
    const vv_vastu_plan *plan, const vv_vastu_point *corner, size_t count, vv_vastu_point a,
    vv_vastu_point b, double wall_tolerance, vv_vastu_door_pada *out) {
    vv_vastu_entrance door;
    enum vv_vastu_status status;
    vv_vastu_point p, q;
    double area, wx, wy, where[3];
    int square[3], k;
    size_t i, n;
    const vv_vastu_door_pada none = {0, 0, 0, 0, 0, 0};
    if (!out) return VV_VASTU_INVALID;
    *out = none;
    status = vv_vastu_locate_entrance(plan, corner, count, a, b, wall_tolerance, &door);
    if (status) return status;
    status = vv_vastu_outline(corner, count, &n, &area, NULL);
    if (status) return status;
    if (n != 4) return VV_VASTU_BAD_OUTLINE;
    for (i = 0; i < 4; ++i) {
        vv_vastu_point r = corner[i], s = corner[(i + 1) % 4], t = corner[(i + 2) % 4];
        double dot = (s.x - r.x) * (t.x - s.x) + (s.y - r.y) * (t.y - s.y);
        if (fabs(dot) > 1e-3 * hypot(s.x - r.x, s.y - r.y) * hypot(t.x - s.x, t.y - s.y))
            return VV_VASTU_BAD_OUTLINE;
    }
    if (door.facing.direction % 2 == 0) return VV_VASTU_BAD_OUTLINE;
    p = corner[door.wall - 1];
    q = corner[door.wall % 4];
    /* Run the wall clockwise as seen on the ground. */
    if ((area > 0) != (plan->y_down != 0)) {
        vv_vastu_point swap = p;
        p = q;
        q = swap;
    }
    wx = q.x - p.x;
    wy = q.y - p.y;
    where[0] = ((a.x - p.x) * wx + (a.y - p.y) * wy) / (wx * wx + wy * wy);
    where[1] = ((b.x - p.x) * wx + (b.y - p.y) * wy) / (wx * wx + wy * wy);
    if (where[0] > where[1]) {
        double swap = where[0];
        where[0] = where[1];
        where[1] = swap;
    }
    where[2] = (where[0] + where[1]) / 2;
    for (k = 0; k < 3; ++k) {
        /* A jamb ending exactly on a line does not enter the next square. */
        double at = 9 * where[k] + (k == 1 ? -1e-9 : 1e-9);
        square[k] = at < 0 ? 1 : at >= 9 ? 9 : (int)at + 1;
    }
    out->side = door.facing.direction;
    out->first = square[0];
    out->last = square[1];
    out->square = square[2];
    /* E, S, W, N are directions 3, 5, 7, 1. */
    out->pada = ((out->side + 5) % 8 / 2 * 8 + out->square - 1) % 32 + 1;
    out->has_rule = out->square < 9;
    return VV_VASTU_OK;
}
#endif
