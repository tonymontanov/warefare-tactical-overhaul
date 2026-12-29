// Включается в run() после основных карточек. У вариантов с __ остаётся
// карточка базового отряда. Оружие выбирается по mesh таблицы guns.
{
    const string mp5="hkmp5",m16="m16",m21="wto_m21",m60="wto_m60";
    const string mm1="wto_mm1",barrett="barret",m4="m4";
    const string support="sit_shoot_minimi",at="sit_shoot_ptur";
    const string sc1="saudi_crew_01",sc2="saudi_crew_02",sc3="saudi_crew_03";
    card("saudi_tank_crew_01",{{sc1,calm,mp5,1.48,84,98},{sc3,move,mp5,.63,116,100},{sc2,sit,mp5,2.64,61,105}});
    card("saudi_btr_crew_01",{{sc2,move,mp5,2.73,61,98},{sc1,st,mp5,.6,105,103}});
    card("saudi_heli_crew_01",{{sc3,calm,mp5,1.02,101,99},{sc2,sit,mp5,2.85,72,105}});

    // Написание coucil соответствует игровым идентификаторам.
    card("saudi_coucil",{{"civil_11_skinned","civil_st_walk","",1.14,85,102}});
    card("saudi_coucil_02",{{"civil_09_skinned","civil_st_walk2","",1.85,85,102}});
    card("saudi_sheih",{{"ar_sheih","civil_st_walk","",-.94,85,102}});
    card("saudi_bodyguard_01",{{"ar_bodyguard_01",st,mp5,2.83,65,99},{"ar_bodyguard_02",calm,mp5,1.08,103,103}});
    const string g1="ar_guardian_01",g2="ar_guardian_02",g3="ar_guardian_03",g4="ar_guardian_04";
    card("saudi_guard_01",{{g1,st,m4,.49,108,97},{g3,move,mm1,2.8,62,99},{g2,mg,m60,2.74,104,106}});
    card("saudi_guard_small",{{g1,st,m4,.66,99,97},{g1,sit,m4,2.76,73,104}});
    card("saudi_guard_sniper",{{g1,calm,m4,1.21,106,98},{g4,lay,barrett,2.78,108,105}},48);
    const string officer="ar_policeman_01",police="ar_policeman_02";
    card("saudi_police",{{police,move,mp5,2.7,53,97},{officer,calm,mp5,1.39,86,99},{police,sit,mp5,.4,109,105}});

    const string sniper="wt_snip_01",seal="us_seal_01",r1="wt_rangers_01",r3="wt_rangers_03";
    card("us_rangers_sniper_01",{{sniper,sit,m21,2.70,66,92},{sniper,lay,m21,.27,68,105}},52);
    card("us_seal_team_01",{{seal,"st_shoot_m24",m21,2.58,73,97},{seal,sit,m21,.31,101,105}});
    card("us_rangers_01",{{r2,move,m16,.58,110,97},{r3,st,"wto_m79",2.69,60,98},{r1,mg,m60,.35,66,106}});
    const string p1="us_pmc_01",fast="us_pmc_02",p3="us_pmc_03",p4="us_pmc_04",p5="us_pmc_05";
    card("us_pmc_team_01",{{p4,move,m16,.53,115,97},{p3,st,m16,2.69,61,97},{fast,sit,m16,2.6,86,105}});
    card("us_pmc_escort_01",{{p1,calm,m16,1.54,84,100},{p5,move,m16,2.54,62,99},{p4,sit,m16,.41,102,105}});
    card("us_pmc_atgm_01",{{p4,st,m16,.63,114,98},{fast,"st_stay_ags","metis",2.78,71,105}});
    card("us_delta_01",{{d3,st,m16,2.6,58,96},{d2,st,mm1,.52,119,99},{"wt_delta_05",support,m60,2.68,84,105}});
    const string cia="us_cia_op_01";
    card("us_cia_team_01",{{cia,calm,m16,1.4,88,96},{cia,move,m16,.57,114,99},{cia,sit,m16,2.76,65,105}});
    // У инженеров «Дельты» первой в каждом слоте стоит М-16.
    card("us_delta_01_engineer",{{d3,move,m16,2.73,63,96},{d3,sit,m16,.38,99,104}});

    const string marine="us_infantry_01",rifleman="us_infantry_02";
    card("us_infantry_01",{{rifleman,st,m16,.58,103,97},{marine,sit,m16,2.63,63,99},{marine,mg,m60,2.81,101,106}});
    card("us_mortar_team_01",{{marine,st,m16,.59,118,97},{rifleman,"st_stay_mortar","podnos",2.81,75,104}},48);
    card("us_infantry_ptur_squad_01",{{rifleman,move,m16,.54,108,97},{marine,at,"javelin",2.85,72,105}});
    card("us_infantry_pzrk_squad_01",{{rifleman,st,m16,.64,111,97},{marine,rocket,"stinger",2.71,68,105}});
    const string sapper="us_sapper_02";
    card("us_engineer",{{"us_sapper_01",calm,m16,1.44,83,97},{sapper,move,m16,.51,114,100},{"us_sapper_03",sit,m16,2.62,65,105}});
    card("wto_kit_rangers",{{rifleman,sit,m16,.45,72,103}},66);
    const string beret="us_green_beret_01",val="ar_val_p";
    card("us_green_berets",{{"us_green_beret_03",st,mm1,.61,118,97},{beret,"st_shoot_ptur","javelin",2.77,53,96},{"us_green_beret_02",support,m60,.46,87,106}});
    card("us_green_berets_group",{{beret,st,val,2.56,68,96},{beret,move,val,.5,108,98},{beret,sit,val,2.91,80,105}});
    card("uk_infantry",{{"uk_infantry_03",move,m16,2.63,59,96},{"uk_infantry_02",st,m16,.42,107,99},{"uk_infantry_01",lay,m16,2.82,99,106}});

    const string t1="us_tank_crew_01",t2="us_tank_crew_02",t3="us_tank_crew_03",t4="us_tank_crew_04";
    card("us_tank_crew_01",{{t3,calm,mp5,1.43,83,96},{t2,st,mp5,2.64,53,99},{t3,sit,mp5,.4,108,105}});
    card("us_btr_crew_01",{{t1,move,mp5,.62,100,98},{t4,sit,mp5,2.7,69,105}});
    card("us_heli_crew_01",{{t3,st,mp5,2.62,65,98},{t2,calm,mp5,1.23,103,103}});
    card("us_bunker_team",{{sapper,move,"gl",.56,105,98},{sapper,rocket,"rpoa",2.74,62,105}});
    card("us_delta_sniper_01",{{d1,sit,m21,.63,102,91},{d1,lay,m21,2.88,101,105}},52);
}
