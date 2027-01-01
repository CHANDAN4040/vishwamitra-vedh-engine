# अंक ज्योतिष: मूलांक, भाग्यांक और नामांक (#138)

`include/vv_numerology.h` तीन अंक निकालता है और हर एक के साथ गणना के चरण देता है। यह C99 header है;
इसके लिए लाइब्रेरी, डेटा पैक या इंटरनेट नहीं चाहिए।

**यह केवल जोड़ है।** किसी अंक का स्वभाव, ग्रह, शुभ रंग या फल इसमें नहीं है। अंक ज्योतिष एक पारंपरिक
मान्यता है, वैज्ञानिक निष्कर्ष नहीं।

## पद्धति

| अंक | फ़ंक्शन | डिफ़ॉल्ट नियम |
|---|---|---|
| मूलांक | `vv_num_birth` | जन्म की तारीख (दिन) के अंक जोड़ें। 29 → 11 → 2 |
| भाग्यांक | `vv_num_destiny` | दिन, माह और वर्ष के सभी अंक एक साथ जोड़ें। 29-02-2000 → 15 → 6 |
| नामांक | `vv_num_name` | पूरे नाम के अक्षरों के अंक एक साथ जोड़ें, Chaldean तालिका से |

अंक तब तक जोड़े जाते हैं जब तक 1 से 9 के बीच एक अंक न बचे। परंपराएँ एकमत नहीं हैं, इसलिए तीन विकल्प हैं:

| विकल्प | 0 (डिफ़ॉल्ट) | 1 |
|---|---|---|
| `table` | `VV_NUM_CHALDEAN` | `VV_NUM_PYTHAGOREAN` |
| `reduce_parts` | सब एक साथ जोड़ें | दिन, माह, वर्ष (या नाम का हर शब्द) पहले अलग-अलग घटाएँ, फिर जोड़ें |
| `keep_masters` | 11, 22, 33 भी घटाएँ | 11, 22 या 33 आने पर रुकें, हर भाग के भीतर भी |

`keep_masters` के बिना `reduce_parts` से अंतिम अंक नहीं बदलता, केवल चरण और `compound` बदलते हैं। दोनों साथ
हों तो उत्तर बदल सकता है: 01-01-1980 एक साथ 20 → 2 है, अलग-अलग 1 + 1 + 9 = 11।

`compound` अंतिम बार घटाने से पहले का जोड़ है, जैसे नाम के लिए 35/8 में 35।

## अक्षर तालिका

| अंक | Chaldean | Pythagorean |
|---|---|---|
| 1 | A I J Q Y | A J S |
| 2 | B K R | B K T |
| 3 | C G L S | C L U |
| 4 | D M T | D M V |
| 5 | E H N X | E N W |
| 6 | U V W | F O X |
| 7 | O Z | G P Y |
| 8 | F P | H Q Z |
| 9 | कोई नहीं | I R |

## स्रोत

- Chaldean तालिका: [Satyori](https://satyori.com/glossary/chaldean-numerology/) और
  [Astrotalk](https://astrotalk.com/numerology-in-hindi/chaldean) में एक जैसी मिली। पहला स्रोत इसे Cheiro की
  *Book of Numbers* (1926) से जोड़ता है; वह पुस्तक स्वयं नहीं देखी गई।
- Pythagorean तालिका: [Project Gutenberg 35998](https://www.gutenberg.org/ebooks/35998) की पुस्तक में छपी तालिका।
- डिफ़ॉल्ट भाग्यांक और नामांक: [Astrobix](https://astrobix.com/ankshastra/145-mulank-bhagyank-namank-kya-hai.html)।
- अलग-अलग घटाना और 11, 22, 33: [World Numerology](https://www.worldnumerology.com/Help_08-numerology.html), method A।

ये नाम प्रचलित हैं। तालिकाओं का प्राचीन बेबीलोन या पाइथागोरस से सीधा संबंध यहाँ प्रमाणित नहीं किया गया है।

## इनपुट के नियम

**तारीख:** ग्रेगोरियन, वर्ष 1 से 9999। गलत तारीख (29-02-2023, 31 अप्रैल) पर `VV_NUM_BAD_DATE`। मूलांक के लिए भी
पूरी तारीख देनी होती है ताकि उसकी जाँच हो सके।

**नाम:**

| अक्षर | व्यवहार |
|---|---|
| A-Z, a-z | अंक मिलता है, छोटे-बड़े अक्षर बराबर |
| स्पेस, टैब | शब्द अलग करते हैं, अंक नहीं |
| `-` `'` `.` | कोई अंक नहीं, शब्द अलग नहीं करते |
| देवनागरी या दूसरी लिपि, é जैसे अक्षर, अंक, बाकी चिह्न | `VV_NUM_BAD_LETTER`, और `bad_at` में उसका byte स्थान |
| खाली नाम या कोई अक्षर नहीं | `VV_NUM_EMPTY_NAME` |

असमर्थित अक्षर छोड़ा या बदला नहीं जाता, क्योंकि उससे अंक चुपचाप गलत हो जाता। हिंदी नाम की अंग्रेज़ी वर्तनी
आपको चुननी है: Ram और Raam के अंक अलग हैं।

## उदाहरण

```c
#include "vv_numerology.h"
#include <stdio.h>
#include <string.h>

int main(void) {
    const char *name = "Simran Mehta";
    vv_num_step steps[32];
    vv_num_result r;
    size_t i;

    if (vv_num_birth(2000, 2, 29, NULL, NULL, 0, &r)) return 1;
    printf("मूलांक %d\n", r.number);
    if (vv_num_destiny(2000, 2, 29, NULL, NULL, 0, &r)) return 1;
    printf("भाग्यांक %d\n", r.number);

    if (vv_num_name(name, strlen(name), NULL, steps, 32, &r)) return 1;
    for (i = 0; i < r.step_count && i < 32; ++i)
        if (steps[i].kind == VV_NUM_ADD_LETTER)
            printf("%c=%llu ", name[steps[i].at], steps[i].value);
        else
            printf("| %llu -> %llu ", steps[i].value, steps[i].total);
    printf("\nनामांक %d\n", r.number);
    return 0;
}
```

आउटपुट:

```
मूलांक 2
भाग्यांक 6
S=3 i=1 m=4 r=2 a=1 n=5 M=4 e=5 h=5 t=4 a=1 | 35 -> 8
नामांक 8
```

`steps` छोटा हो तो शुरुआती चरण मिलते हैं और `step_count` पूरी संख्या बताता है।

## समर्थित और शेष

समर्थित: मूलांक, भाग्यांक, नामांक, दो तालिकाएँ, दो तरह का घटाव, 11/22/33, गणना के चरण।

शेष:

- देवनागरी अक्षरों के अंक और कटपयादि; इनके लिए स्रोत और वर्तनी के नियम पहले तय करने होंगे।
- स्वर और व्यंजन के अलग अंक, व्यक्तिगत वर्ष, लो शू ग्रिड, अंकों की मित्रता।
- अंकों के अर्थ और ग्रह।
- Python, JavaScript, Dart और Java bindings।

## टेस्ट

```
cmake -S . -B build
cmake --build build --target vv_numerology_check
ctest --test-dir build -C Debug -R numerology --output-on-failure
```

प्रकाशित और हाथ से हल किए उदाहरण, लीप दिवस, गलत तारीखें, खाली और दूसरी लिपि के नाम जाँचे जाते हैं। 1896 से
2104 की हर तारीख पर चारों तरीके चलाकर चरणों का अंत और 9 से भाग का शेष मिलाया जाता है।
