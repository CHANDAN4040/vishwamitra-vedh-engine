# वास्तु: दिशाएँ और स्थान (#137)

`include/vv_vastu.h` नक्शे की ज्यामिति निकालता है: कोई बिंदु, कमरा या द्वार भवन के
केंद्र से किस दिशा में है। यह C99 header है; इसके लिए लाइब्रेरी, डेटा पैक या इंटरनेट नहीं चाहिए
(Linux पर `-lm` जोड़ें)।

**इसमें कोई पारंपरिक नियम नहीं है।** "यह कमरा यहाँ शुभ है" जैसा निष्कर्ष न रखा गया है, न
निकाला जाता है। दिशाओं के नाम केवल नाम हैं। परिणाम वैज्ञानिक या भविष्यसूचक दावा नहीं है।

## परिभाषाएँ

| विषय | परिभाषा |
|---|---|
| कोण | डिग्री, घड़ी की दिशा में, `0 <= b < 360`। 0 उत्तर, 90 पूर्व। 360 और ऋण कोण इसी सीमा में लाए जाते हैं। |
| उत्तर | `north_deg` = पन्ने के ऊपरी सिरे से उत्तर के तीर तक का कोण। `bearing = plan_bearing - north_deg + declination_deg`। |
| चुंबकीय उत्तर | `VV_VASTU_NORTH_MAGNETIC` के साथ `declination_deg` दें (पूर्व धनात्मक)। मान आपको देना है, इंजन उसका अनुमान नहीं लगाता। |
| इकाई | नक्शे की अपनी इकाई (मीटर, फुट, पिक्सेल)। `metres_per_unit` देने पर दूरी मीटर में भी मिलती है। |
| y अक्ष | `y_down = 0`: y ऊपर बढ़ता है। `1`: नीचे, जैसे स्क्रीन के पिक्सेल में। |
| केंद्र | आप चुनते हैं: कोई बिंदु, `vv_vastu_centroid` (क्षेत्रफल का केंद्र) या `vv_vastu_box_centre` (बाहरी आयत का मध्य)। L आकार में दोनों अलग होते हैं। |
| केंद्र का क्षेत्र | `centre_radius` तक की दूरी `VV_VASTU_CENTRE` है। डिफ़ॉल्ट 0, यानी केवल ठीक वही बिंदु। |
| आठ दिशाएँ | 45° के आठ भाग, हर एक अपनी दिशा पर केंद्रित। उत्तर 337.5° से 22.5° तक। |
| सीमा | ठीक 22.5°, 67.5° आदि घड़ी की दिशा वाले अगले भाग में गिने जाते हैं और दूसरा भाग `alternate` में मिलता है। |

`boundary_tolerance_deg` में कम्पास की त्रुटि दें। सीमा के इतने पास के बिंदु पर `alternate` भरा
मिलेगा, यानी दिशा पक्की नहीं है।

## इनपुट

- **कमरा:** कोनों की सूची, क्रम किसी भी ओर। `vv_vastu_centroid` से मध्य निकालकर
  `vv_vastu_locate` में दें, या `vv_vastu_room_shares` से आठों दिशाओं में क्षेत्रफल का अनुपात लें।
  अनुपात में भाग केंद्र पर मिलते हैं, `centre_radius` इसमें लागू नहीं होता।
- **प्रवेश द्वार:** द्वार के दोनों सिरे और भवन की बाहरी रेखा। `vv_vastu_locate_entrance` दो अलग
  उत्तर देता है: `position` (केंद्र से द्वार कहाँ है) और `facing` (द्वार किस ओर खुलता है)।

## उदाहरण

```c
#include "vv_vastu.h"
#include <stdio.h>

int main(void) {
    /* 10 x 8 मीटर का भवन; उत्तर का तीर पन्ने पर 30 डिग्री दाईं ओर झुका है। */
    vv_vastu_point home[] = {{0, 0}, {10, 0}, {10, 8}, {0, 8}};
    vv_vastu_point kitchen[] = {{7, 0}, {10, 0}, {10, 3}, {7, 3}}, centre, middle;
    vv_vastu_point left = {4, 0}, right = {5, 0};
    vv_vastu_plan plan = {0};
    vv_vastu_place place;
    vv_vastu_entrance door;

    if (vv_vastu_centroid(home, 4, &centre, NULL)) return 1;
    plan.centre_x = centre.x;
    plan.centre_y = centre.y;
    plan.north = VV_VASTU_NORTH_TRUE;
    plan.north_deg = 30;
    plan.boundary_tolerance_deg = 2;

    if (vv_vastu_centroid(kitchen, 4, &middle, NULL)) return 1;
    if (vv_vastu_locate(&plan, middle, &place)) return 1;
    printf("%s %.1f\n", vv_vastu_direction_name(place.direction, 1), place.bearing);

    if (vv_vastu_locate_entrance(&plan, home, 4, left, right, 0.01, &door)) return 1;
    printf("%s, %s\n", vv_vastu_direction_name(door.position.direction, 1),
           vv_vastu_direction_name(door.facing.direction, 1));
    return 0;
}
```

आउटपुट:

```
पूर्व 95.5
आग्नेय, आग्नेय
```

## स्थिति (status)

| मान | अर्थ |
|---|---|
| `VV_VASTU_OK` | परिणाम पूरा है। |
| `VV_VASTU_NORTH_UNKNOWN` | उत्तर नहीं दिया गया। `plan_bearing` और दूरी मिलती है, दिशा नहीं। |
| `VV_VASTU_INVALID` | null, NaN, अनंत या सीमा से बाहर का मान। |
| `VV_VASTU_BAD_OUTLINE` | तीन से कम कोने, शून्य क्षेत्रफल, या एक-दूसरे को काटती या छूती दीवारें। |
| `VV_VASTU_NOT_ON_WALL` | द्वार के दोनों सिरे किसी एक दीवार पर नहीं हैं। |

जो मान निकाला नहीं जा सकता वह NaN होता है और दिशा `VV_VASTU_NONE`।

## समर्थित और शेष

समर्थित: घुमाया हुआ नक्शा, सही और चुंबकीय उत्तर, आठ दिशाएँ और केंद्र, L जैसे आकार, कमरे का दिशावार
अनुपात, द्वार की स्थिति और मुख, सीमा की अनिश्चितता।

शेष:

- पारंपरिक नियम: कौन-सा स्थान कहाँ, द्वार के पद, वास्तु पुरुष मंडल (64 या 81 पद), आयादि। हर नियम
  ग्रंथ, संस्करण और पृष्ठ के साथ अलग परत में जोड़ना है। ग्रंथ अभी तय नहीं है।
- सोलह दिशाओं का विभाजन, घुमावदार दीवारें, बीच के खुले आँगन वाली रेखा, कई मंज़िलें।
- फोटो या PDF नक्शे की पहचान, चुंबकीय declination की गणना।
- Python, JavaScript, Dart और Java bindings। दूसरे चरण के बाकी headers की तरह यह भी अभी केवल C में है।

लाल किताब के [संपत्ति-दिशा संदर्भ](LAL_KITAB.md#palm-sign-chart-and-property-directions) अलग हैं
और यहाँ इस्तेमाल नहीं होते।

## टेस्ट

```
cmake -S . -B build
cmake --build build --target vv_vastu_check
ctest --test-dir build -C Debug -R vastu --output-on-failure
```

कमरे के अनुपात 50 स्थितियों में स्वतंत्र बिंदु-गणना (400 x 400) से मिलाए जाते हैं। केंद्र, सीमाएँ और
द्वार हाथ से निकाले मानों से जाँचे जाते हैं।
