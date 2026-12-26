#pragma once
#include "mog93_sizes.h"

namespace beng {
// Полуразмеры и смещения в локальных осях корпуса. Учитываем и lbox,
// и выступающие на уровне земли части моделей. Общая таблица не меняется.
inline const auto sizes=[]{
    auto t=mog::builder::sizes;
    // У трёх домов Chenini часть наружных стен двора выходит за lbox.
    t["ar_chenini_house_02"]={6.4,6.98,0,0};
    t["ar_chenini_house_03"]={6.65,7.85,-.1,-.06};
    t["ar_chenini_house_04"]={7.64,8.29,0,0};
    t["ar_oldbuilding_01"]={6.4,4.85,0,0};
    t["ar_oldbuilding_02"]={3.4,3.4,0,0};
    t["ar_mechet_01_side"]={3.7,8.4,.86,-1.1};
    t["ar_cafe_02"]={3.3,4.8,0,-.15};
    t["ar_oldbuilding_05"]={6.3,4.2,-.12,.1};
    t["ar_shop_05"]={5.12,4.1,-1.09,-1.19};
    return t;
}();
}
