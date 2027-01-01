#ifndef VV_PALM_REVIEW_H
#define VV_PALM_REVIEW_H
#include "vv_palmistry.h"
#include "vv_palm_vision.h"

/* Editorial reading notes. Each topic keeps its original catalog locator. */
static inline const char *vv_pm_note(int topic, int lang) {
    static const char *const notes[][3] = {
        {"Trace the arc around the thumb base. It cannot measure lifespan.","अंगूठे के आधार का घुमाव देखें। इससे आयु नहीं मापी जाती।","अङ्गुष्ठमूलस्य वक्रतां पश्येत्। आयुर्न मीयते।"},
        {"Compare the start with the life line. Record a gap separately.","जीवन रेखा से शुरुआत मिलाएँ। अंतर अलग दर्ज करें।","जीवनरेखया सह आरम्भं तुलयेत्। अन्तरं पृथक् लिखेत्।"},
        {"Trace the upper transverse crease below the fingers.","अंगुलियों के नीचे ऊपरी आड़ी रेखा देखें।","अङ्गुलीनामधः ऊर्ध्वस्थां तिर्यग्रेखां पश्येत्।"},
        {"Follow the central vertical trace toward the middle finger.","मध्यमा की ओर जाती बीच की खड़ी रेखा देखें।","मध्यमाभिमुखीं मध्यस्थामूर्ध्वरेखां पश्येत्।"},
        {"Follow the line toward the ring finger and verify its origin.","अनामिका की ओर जाती रेखा का आरंभ जाँचें।","अनामिकाभिमुखायाः रेखायाः आरम्भं परीक्षेत।"},
        {"Distinguish the two Mars regions from the central plain.","मंगल के दोनों क्षेत्रों को बीच के मैदान से अलग रखें।","मङ्गलक्षेत्रद्वयं मध्यक्षेत्रात् पृथक् ज्ञेयम्।"},
        {"Inspect the pad below the index finger.","तर्जनी के नीचे का उभार देखें।","तर्जन्यधः उन्नतिं पश्येत्।"},
        {"Inspect the pad below the middle finger.","मध्यमा के नीचे का उभार देखें।","मध्यमाधः उन्नतिं पश्येत्।"},
        {"Inspect the pad below the ring finger.","अनामिका के नीचे का उभार देखें।","अनामिकाधः उन्नतिं पश्येत्।"},
        {"Inspect the pad below the little finger.","कनिष्ठा के नीचे का उभार देखें।","कनिष्ठाधः उन्नतिं पश्येत्।"},
        {"Inspect the outer lower palm opposite the thumb.","अंगूठे के सामने हथेली का बाहरी निचला भाग देखें।","अङ्गुष्ठविपरीतं बाह्यमधोभागं पश्येत्।"},
        {"Inspect the fleshy region at the thumb base.","अंगूठे के आधार का उभार देखें।","अङ्गुष्ठमूलस्य उन्नतिं पश्येत्।"},
        {"Look for a split that rejoins the same line.","एक ही रेखा का बँटकर फिर मिलना देखें।","एकस्या रेखायाः भेदं पुनर्मेलनं च पश्येत्।"},
        {"Check whether two strokes cross.","दो रेखाओं का कटाव जाँचें।","रेखाद्वयस्य छेदं परीक्षेत।"},
        {"Check for several strokes meeting at one point.","एक बिंदु पर कई रेखाओं का मिलना जाँचें।","एकबिन्दौ बहुरेखाणां सङ्गमं परीक्षेत।"},
        {"Verify four closed sides.","चार बंद भुजाएँ जाँचें।","चतस्रः भुजाः परीक्षेत।"},
        {"The passage specifies two fish at the palm centre.","पाठ में हथेली के बीच दो मछलियों का उल्लेख है।","पाठे करतलमध्ये मत्स्यद्वयम् उक्तम्।"},
        {"The text compares the outline with a conch.","ग्रंथ आकृति की तुलना शंख से करता है।","ग्रन्थे आकृतिः शङ्खेन तुल्यते।"},
        {"The passage names a disc-shaped pattern.","पाठ में चक्र जैसी आकृति है।","पाठे चक्राकृतिः उक्ता।"},
        {"Verify three joined sides.","तीन जुड़ी भुजाएँ जाँचें।","तिस्रः संयुक्ताः भुजाः परीक्षेत।"},
        {"Compare fingers on the same hand from a common baseline.","एक ही हाथ की अंगुलियाँ समान आधार से मापें।","एकस्य हस्तस्य अङ्गुलीः समानमूलात् मापयेत्।"},
        {"Record smooth or prominent joints by finger.","हर अंगुली के पोर सपाट या उभरे हुए दर्ज करें।","प्रत्यङ्गुलि समानि उन्नतानि वा पर्वाणि लिखेत्।"},
        {"Note relative nail length separately from width.","नाखून की अधिक लंबाई चौड़ाई से अलग दर्ज करें।","नखस्य दैर्घ्यं विस्तारात् पृथक् लिखेत्।"},
        {"Record short length using the same comparison scale.","समान पैमाने पर छोटी लंबाई दर्ज करें।","समानमानेन ह्रस्वत्वं लिखेत्।"},
        {"Record flatness independently of length.","सपाटपन लंबाई से अलग दर्ज करें।","समतां दैर्घ्यात् पृथक् लिखेत्।"},
        {"Forehead shape is a historical topic only.","माथे की आकृति केवल ऐतिहासिक विषय है।","ललाटाकृतिः केवलम् ऐतिहासिको विषयः।"},
        {"Eye shape is a historical topic only.","आँखों का आकार केवल ऐतिहासिक विषय है।","नेत्राकृतिः केवलम् ऐतिहासिको विषयः।"},
        {"Nose shape is a historical topic only.","नाक की आकृति केवल ऐतिहासिक विषय है।","नासिकाकृतिः केवलम् ऐतिहासिको विषयः।"},
        {"Ear shape is a historical topic only.","कान की आकृति केवल ऐतिहासिक विषय है।","कर्णाकृतिः केवलम् ऐतिहासिको विषयः।"},
        {"Chin shape is a historical topic only.","ठुड्डी की आकृति केवल ऐतिहासिक विषय है।","चिबुकाकृतिः केवलम् ऐतिहासिको विषयः।"},
        {"Keep dark spots distinct from moles and birthmarks.","धब्बे को तिल या जन्मचिह्न से अलग रखें।","कृष्णबिन्दुं तिलकात् जन्मचिह्नाच्च पृथक् लिखेत्।"},
        {"Page 9 discusses forehead, temple and throat locations.","पृष्ठ 9 पर माथा, कनपटी और गला वर्णित हैं।","नवमे पृष्ठे ललाटं शङ्खप्रदेशः कण्ठश्च वर्णिताः।"},
        {"Record the site only. The source critiques birthmark beliefs.","केवल स्थान लिखें। स्रोत जन्मचिह्न की मान्यताओं की समीक्षा करता है।","स्थानमात्रं लिखेत्। ग्रन्थे जन्मचिह्नमतानां समीक्षा अस्ति।"},
        {"Check for a three-pronged figure.","तीन शाखाओं वाली आकृति जाँचें।","त्रिशाखाम् आकृतिं परीक्षेत।"},
        {"Compare the historical claim with the published critique.","ऐतिहासिक दावे और उसकी समीक्षा की तुलना करें।","पुरातनमतं तस्य समीक्षया सह तुलयेत्।"}
    };
    return topic>=0 && (size_t)topic<sizeof notes/sizeof notes[0] &&
           lang>=0 && lang<3 ? notes[topic][lang] : NULL;
}

/* Exact keys for the locations indexed on p.9 of the Edinburgh scan.
 * Birthmark locations remain caller observations only. */
static inline enum vv_sm_status vv_pm_site(const vv_pm_observation *o,int lang,
        const char **site) {
    static const char *const rows[][4]={
        {"forehead","Forehead","माथा","ललाटम्"},
        {"temple","Temple","कनपटी","शङ्खप्रदेशः"},
        {"throat","Throat","गला","कण्ठः"},
        {"arm","Arm","बाँह","बाहुः"},
        {"leg","Leg","पैर","पादः"},
        {"back","Back","पीठ","पृष्ठम्"},
        {"palm","Palm","हथेली","करतलम्"}
    };
    if (!site) return VV_SM_INVALID;
    *site=NULL;
    if (!vv_pm_valid(o) || lang<0 || lang>2 ||
        (o->topic!=VV_PM_MOLE && o->topic!=VV_PM_BIRTHMARK)) return VV_SM_INVALID;
    if (o->state<VV_PM_ABSENT) return VV_SM_MISSING;
    if (o->state==VV_PM_ABSENT) return VV_SM_NO_REFERENCE;
    for (size_t i=0;i<sizeof rows/sizeof rows[0];++i)
        if (!strcmp(rows[i][0],o->location)) {
            if (o->topic==VV_PM_MOLE && i>=3) return VV_SM_NO_REFERENCE;
            *site=rows[i][1+lang];
            return VV_SM_OK;
        }
    return VV_SM_NO_REFERENCE;
}

enum vv_pm_relation { VV_PM_ORIGIN, VV_PM_JOINED, VV_PM_SEPARATE };
typedef struct { int page; const char *chapter, *note; } vv_pm_reading;

/* All relations below cite Cheiro, Palmistry for All (1916). */
static inline enum vv_sm_status vv_pm_read_pair(const vv_pm_observation *line,
        const vv_pm_observation *anchor, int relation, int lang, vv_pm_reading *out) {
    static const struct { int line, anchor, relation, page; const char *chapter, *text[3]; } rules[] = {
        {VV_PM_HEAD,VV_PM_LIFE,VV_PM_JOINED,16,"I.II",
         {"Cheiro treats a shared start as a separate pattern and then considers direction.","कीरो साझा आरंभ के बाद रेखा की दिशा को अलग से देखते हैं।","कीरो संयुक्तारम्भानन्तरं रेखादिशं विचारयति।"}},
        {VV_PM_HEAD,VV_PM_LIFE,VV_PM_SEPARATE,19,"I.II",
         {"Cheiro distinguishes a small gap from a wide separation.","कीरो छोटे अंतर और अधिक दूरी को अलग मानते हैं।","कीरो लघ्वन्तरं महदन्तरं च पृथक् मन्यते।"}},
        {VV_PM_FATE,VV_PM_LIFE,VV_PM_ORIGIN,50,"I.V",
         {"Cheiro associates this origin with personal effort.","कीरो इस उद्गम को स्वयं के प्रयास से जोड़ते हैं।","कीरो एतदुद्गमं स्वप्रयत्नेन योजयति।"}},
        {VV_PM_SUN,VV_PM_FATE,VV_PM_ORIGIN,63,"I.VI",
         {"Cheiro links this origin with recognition in one's chosen work.","कीरो इसे चुने हुए काम में पहचान का प्रतीक मानते हैं।","कीरो एतत् स्वकर्मणि यशसः प्रतीकं मन्यते।"}},
        {VV_PM_SUN,VV_PM_HEAD,VV_PM_ORIGIN,63,"I.VI",
         {"Cheiro links this pattern with intellectual work.","कीरो इसे बौद्धिक श्रम से जोड़ते हैं।","कीरो एतत् बौद्धिकश्रमेण योजयति।"}},
        {VV_PM_SUN,VV_PM_HEART,VV_PM_ORIGIN,63,"I.VI",
         {"Cheiro connects this pattern with the role of affection.","कीरो इसे स्नेह की भूमिका से जोड़ते हैं।","कीरो एतत् स्नेहेन योजयति।"}},
        {VV_PM_SUN,VV_PM_MOON_MOUNT,VV_PM_ORIGIN,63,"I.VI",
         {"Cheiro emphasises the influence of other people.","कीरो दूसरों के प्रभाव पर जोर देते हैं।","कीरो अन्येषां प्रभावं प्रमुखं मन्यते।"}}
    };
    if (!out) return VV_SM_INVALID;
    out->page=0; out->chapter=NULL; out->note=NULL;
    if (!vv_pm_valid(line) || !vv_pm_valid(anchor) || lang<0 || lang>2 ||
        relation<0 || relation>VV_PM_SEPARATE) return VV_SM_INVALID;
    if (line->side!=anchor->side) return VV_SM_MIXED_HANDS;
    if (line->state<VV_PM_ABSENT || anchor->state<VV_PM_ABSENT) return VV_SM_MISSING;
    if (line->state!=VV_PM_PRESENT || anchor->state!=VV_PM_PRESENT) return VV_SM_CONFLICT;
    for (size_t i=0;i<sizeof rules/sizeof rules[0];++i)
        if (rules[i].line==line->topic && rules[i].anchor==anchor->topic && rules[i].relation==relation) {
            out->page=rules[i].page; out->chapter=rules[i].chapter; out->note=rules[i].text[lang];
            return VV_SM_OK;
        }
    return VV_SM_NO_REFERENCE;
}

/* Synthetic upright crops only. Thumb side is an image coordinate,
 * independent of physical hand. Consumes a disposable mask. */
typedef struct {
    unsigned suggested, ambiguous;
    size_t unclassified;
} vv_pm_candidates;
static inline enum vv_pv_status vv_pm_suggest(uint8_t *mask,size_t bytes,size_t w,size_t h,
        const vv_pv_result *box,int thumb_at_left,uint32_t *queue,size_t slots,
        vv_pm_candidates *out) {
    const vv_pm_candidates empty={0,0,0};
    if (!out) return VV_PV_INVALID;
    *out=empty;
    if (!mask || !queue || !box || w<32 || h<32 || w>4096 || h>4096 ||
        bytes<w*h || slots<w*h || (thumb_at_left!=0 && thumb_at_left!=1) ||
        box->right>=w || box->bottom>=h || box->left>=box->right || box->top>=box->bottom ||
        box->right-box->left<16 || box->bottom-box->top<16) return VV_PV_INVALID;
    size_t bw=box->right-box->left, bh=box->bottom-box->top;
    for (size_t i=0;i<w*h;++i) {
        if (!mask[i]) continue;
        size_t lo=w,hi=0,top=h,bottom=0,n=1;
        queue[0]=(uint32_t)i;
        mask[i]=0;
        for (size_t j=0;j<n;++j) {
            size_t x=queue[j]%w,y=queue[j]/w;
            if (x<lo) lo=x;
            if (x>hi) hi=x;
            if (y<top) top=y;
            if (y>bottom) bottom=y;
            for (size_t v=y?y-1:0;v<=y+1 && v<h;++v)
                for (size_t u=x?x-1:0;u<=x+1 && u<w;++u) {
                    size_t k=v*w+u;
                    if (mask[k]) {
                        mask[k]=0;
                        queue[n++]=(uint32_t)k;
                    }
                }
        }
        if (lo<box->left || hi>box->right || top<box->top || bottom>box->bottom) {
            ++out->unclassified;
            continue;
        }
        size_t x=(lo+hi-2*box->left)*50/bw,y=(top+bottom-2*box->top)*50/bh;
        if (!thumb_at_left) x=100-x;
        size_t dx=(hi-lo)*100/bw,dy=(bottom-top)*100/bh;
        int topic=-1;
        if (dx>=30 && dy<=15) {
            if (y>=12 && y<=33) topic=VV_PM_HEART;
            if (y>=39 && y<=58) topic=VV_PM_HEAD;
        } else if (dy>=25 && dx<=18) {
            if (x>=10 && x<=33 && dx>=5) topic=VV_PM_LIFE;
            if (x>=42 && x<=56 && dx<=8) topic=VV_PM_FATE;
            if (x>=62 && x<=78 && dx<=8) topic=VV_PM_SUN;
        }
        if (topic<0) { ++out->unclassified; continue; }
        unsigned bit=1u<<topic;
        if ((out->suggested|out->ambiguous)&bit) {
            out->ambiguous|=bit;
            out->suggested&=~bit;
        } else out->suggested|=bit;
    }
    return out->suggested ? VV_PV_OK : VV_PV_RETAKE;
}

static inline enum vv_sm_status vv_pm_confirm(const vv_pm_candidates *c,int topic,
        int side,int confirmed,vv_pm_observation *out) {
    const vv_pm_observation empty={-1,0,VV_PM_UNSET,NULL};
    if (!out) return VV_SM_INVALID;
    *out=empty;
    if (!c || topic<0 || topic>VV_PM_SUN || (side!=VV_SM_LEFT && side!=VV_SM_RIGHT) ||
        (confirmed!=0 && confirmed!=1)) return VV_SM_INVALID;
    if (!confirmed) return VV_SM_MISSING;
    if (c->ambiguous&(1u<<topic)) return VV_SM_CONFLICT;
    if (!(c->suggested&(1u<<topic))) return VV_SM_NO_REFERENCE;
    out->topic=topic; out->side=side; out->state=VV_PM_PRESENT; out->location="palm";
    return VV_SM_OK;
}
#endif
