-- addTank(�������������, ����������)
-- addCar(�������������, ����������)
-- addHeli(�������������, ����������)
-- addSquad(�������������, ����������)

Reserves = 
{
	intro = function()
		addCar("car_dpv", 1) -- W0: DPV and the ATGM team only (decisions of the user, 2026-11-15); W3: 150 + 270 = 420 command points; W0: base_points 600 in spawns.xml, a margin for the men lost before the reinforcement (-50 each; decision of the user, 2026-11-16)
		addSquad("us_pmc_atgm_01", 1) -- W3: the PMC ATGM team instead of the army one (W0: instead of the marines; decision of the user, 2026-11-15)

	end,
	mission_camp = function()
		-- addTank("tank_m113_m240_arm", 1) -- W0: only the PMC on the first missions (decision of the user, 2026-11-16)
		-- addSquad("us_rangers_01", 1) -- W3: the PMC fight here instead of the rangers and the marines (decision of the user, 2026-11-15)
		-- addSquad("wto_fire_support", 1) -- W6: instead of the SMAW and MG teams below (decisions of the user, 2026-11-11, 2026-11-14); -- W0: only the PMC on the first missions (decision of the user, 2026-11-16)
		-- addSquad("us_infantry_ptur_squad_01", 1) -- W0: only the PMC on the first missions (decision of the user, 2026-11-16)
		-- addSquad("us_infantry_01", 3) -- W3: see the rangers above
		addSquad("us_pmc_team_01", 2) -- W3: the PMC (decision of the user, 2026-11-15)
		addSquad("us_pmc_fs_01", 1) -- W3: the PMC (decision of the user, 2026-11-15)
		-- addSquad("us_mg_team_01", 1)
		-- addSquad("us_smaw_team_01", 1)
		addCar("car_hummer_m240", 1)
		addCar("car_hummer_pulemet", 1)
	end,
	a3_region = function()
		addTank("tank_bradley_base", 3)
		addTank("tank_m113_m240_arm", 2)
		addTank("tank_m113_m240", 2)
		addTank("tank_m113_base", 1)
		addTank("tank_abrams_base",1)
		-- addSquad("us_rangers_01", 1) -- W0: no rangers in the shop of the mission a3_region (decision of the user, 2026-11-17)
		addSquad("us_pmc_team_01", 2) -- W3: the PMC (decision of the user, 2026-11-15)
		addSquad("us_pmc_fs_01", 2) -- W3: the PMC (decision of the user, 2026-11-15)
		addSquad("us_pmc_atgm_01", 1) -- W3: the PMC (decision of the user, 2026-11-15)
		addSquad("wto_fire_support", 1) -- W6: instead of the SMAW and MG teams below (decisions of the user, 2026-11-11, 2026-11-14)
		addSquad("us_infantry_ptur_squad_01", 1)
		addSquad("us_mortar_team_01", 1) -- W3: mortar team of the marines (decision of the user, 2026-11-14)
		addSquad("us_infantry_01", 3)
		-- addSquad("us_mg_team_01", 1)
		-- addSquad("us_smaw_team_01", 1)
		addSquad("us_engineer", 2)
		-- addSquad("us_rangers_sniper_01", 1) -- W0: no snipers in the shop up to missionN2: the only sniper squad is Green-1 of intro (decision of the user, 2026-11-20)
		addCar("car_hummer_m240_arm2", 1)
		addCar("car_hummer_pulemet_arm", 1)
		addCar("car_hummer_40mm", 1)
	end,
	mission3a = function()
		addTank("tank_bradley_base", 3)
		addTank("tank_bradley_arm", 2)
		addTank("tank_abrams_base", 3)
		addTank("tank_m113_m240_arm2", 2)
		addTank("tank_m113_40mm_base", 1)
		addTank("tank_m113_arm", 2)
		-- addSquad("us_rangers_01", 2) -- W0: the rangers come only with the Black Hawks of mission3a; in the shop from region1 on (decision of the user, 2026-11-18)
		-- addSquad("us_rangers_sniper_01", 1) -- W0: no snipers in the shop up to missionN2: the only sniper squad is Green-1 of intro (decision of the user, 2026-11-20)
		addSquad("wto_fire_support", 1) -- W6: instead of the SMAW and MG teams below (decisions of the user, 2026-11-11, 2026-11-14)
		addSquad("us_infantry_ptur_squad_01", 1)
		addSquad("us_mortar_team_01", 1) -- W3: mortar team of the marines (decision of the user, 2026-11-14)
		addSquad("us_infantry_01", 3)
		-- addSquad("us_mg_team_01", 1)
		-- addSquad("us_smaw_team_01", 1)
		addCar("car_hummer_pulemet_arm2", 1)
		addCar("car_hummer_m240_arm2", 2)
		addCar("car_hummer_40mm_arm", 1)
		addCar("car_hummer_ptur", 1)
	end,
	region1 = function()
		addTank("tank_bradley_base", 2)
		addTank("tank_bradley_arm", 2)
		addTank("tank_abrams_arm", 1)
		addTank("tank_abrams_muss", 1)
		addTank("tank_abrams_base", 3)
		addTank("tank_m113_40mm_arm", 1)
		addTank("tank_m113_40mm_base", 1)
		addTank("tank_m113_arm2", 1)
		addTank("tank_m113_arm", 1)
		addTank("tank_m113_missile", 1)
		addTank("tank_m113_m240", 2)
		addCar("car_arv_base", 1)
		addSquad("us_rangers_01", 3)
		-- addSquad("us_rangers_sniper_01", 2) -- W0: no snipers in the shop up to missionN2: the only sniper squad is Green-1 of intro (decision of the user, 2026-11-20)
		addSquad("wto_fire_support", 2) -- W6: instead of the SMAW and MG teams below (decisions of the user, 2026-11-11, 2026-11-14)
		addSquad("us_infantry_ptur_squad_01", 2)
		addSquad("us_mortar_team_01", 1) -- W3: mortar team of the marines (decision of the user, 2026-11-14)
		addSquad("us_infantry_01", 8)
		-- addSquad("us_mg_team_01", 2)
		-- addSquad("us_smaw_team_01", 2)
		addSquad("us_engineer", 2)
		addCar("car_hummer_pulemet_arm2", 1)
		addCar("car_hummer_40mm_arm2", 1)
		addCar("car_hummer_ptur", 1)
		addCar("car_hummer_m240", 2)
		-- addTank("tank_crusader", 1) -- W0: no artillery in the shop of region1 (decision of the user, 2026-11-21)
		-- addTank("tank_mlrs", 1) -- W0: no artillery in the shop of region1 (decision of the user, 2026-11-21)
	end,
	mission11a = function()
		-- W0: vehicles - only the stock variant of a family (base armour, the cheapest weapon); the player upgrades it in the panel for command points; a small reserve: the player keeps his army, bonus units come to the reserve (decision of the user, 2026-11-26)
		addTank("tank_m113_m240", 2) -- W0: was tank_m113_40mm_arm2 2, tank_m113_arm2 2
		addTank("tank_abrams_base", 2) -- W0: was tank_abrams_arm 3, tank_abrams_muss 2, tank_abrams_base 4
		addTank("tank_bradley_base", 2) -- W0: was tank_bradley_muss 3, tank_bradley_arm 3
		addTank("tank_crusader", 3)
		addTank("tank_mlrs", 1)
		addTank("tank_paladin", 1) -- W3: M109A6 Paladin where artillery can join the battle group (decision of the user, 2026-11-15)
		addHeli("vertolet_apache_base", 2) -- W0: was vertolet_apache_nurs 2, vertolet_apache_ptur 2
		addHeli("vertolet_blackhawk_base", 1) -- W0: was vertolet_blackhawk_nurs 2
		addSquad("us_rangers_01", 2) -- W0: was 4
		-- addSquad("us_rangers_sniper_01", 3) -- W0: no snipers in the shop up to missionN2: the only sniper squad is Green-1 of intro (decision of the user, 2026-11-20)
		addSquad("wto_fire_support", 2) -- W6: instead of the SMAW and MG teams below (decisions of the user, 2026-11-11, 2026-11-14)
		addSquad("us_infantry_ptur_squad_01", 2) -- W0: was 3
		addSquad("us_infantry_01", 3) -- W0: was 7
		-- addSquad("us_mg_team_01", 2)
		-- addSquad("us_smaw_team_01", 2)
		addSquad("us_engineer", 2) -- W0: was 4
		addCar("car_hummer_m240", 2) -- W0: was car_hummer_pulemet_arm2 2, car_hummer_40mm_arm2 2, car_hummer_ptur 2
		addCar("car_arv_base", 2) -- W0: was car_arv_40mm_base 2, car_arv_arm 2, car_arv_base 2
	end,
	missionN2 = function()
		addTank("tank_m113_arm2", 1)
		addTank("tank_m113_missile", 1)
		addTank("tank_m113_m240", 2)
		addTank("tank_paladin", 1) -- W3: M109A6 Paladin where artillery can join the battle group (decision of the user, 2026-11-15)
		addSquad("us_rangers_01", 2)
		addSquad("us_infantry_01", 3)
		addSquad("wto_fire_support", 1) -- W6: instead of the SMAW and MG teams below (decisions of the user, 2026-11-11, 2026-11-14)
		addSquad("us_infantry_ptur_squad_01", 1)
		addSquad("us_mortar_team_01", 1) -- W3: mortar team of the marines (decision of the user, 2026-11-14)
		-- addSquad("us_mg_team_01", 1)
		-- addSquad("us_smaw_team_01", 1)
		addCar("car_hummer_pulemet_arm2", 2)
		addCar("car_arv_40mm_arm", 1)
		addCar("car_arv_arm", 2)
	end,
	mission_airport = function()
		addTank("tank_m113_40mm_arm2", 1)
		addTank("tank_m113_arm2", 1)
		addTank("tank_m113_missile", 1)
		addTank("tank_m113_base", 3)
		addTank("tank_m163_base", 2)
		addTank("tank_abrams_base", 3)
		addTank("tank_abrams_arm", 1)
		addTank("tank_bradley_base", 3)
		addTank("tank_bradley_arm", 1)
		addSquad("us_rangers_01", 3)
		addSquad("us_rangers_sniper_01", 2)
		addSquad("wto_fire_support", 2) -- W6: instead of the SMAW and MG teams below (decisions of the user, 2026-11-11, 2026-11-14)
		addSquad("us_infantry_ptur_squad_01", 2)
		addSquad("us_mortar_team_01", 1) -- W3: mortar team of the marines (decision of the user, 2026-11-14)
		addSquad("us_infantry_01", 5)
		-- addSquad("us_mg_team_01", 2)
		-- addSquad("us_smaw_team_01", 2)
		addSquad("us_engineer", 2)
		addSquad("us_infantry_pzrk_squad_01", 2)
		addCar("car_hummer_40mm_arm2", 2)
		addCar("car_hummer_pulemet_arm2", 2)
		addCar("car_hummer_ptur", 1)
		addCar("car_hummer_stinger", 1)
		addHeli("vertolet_blackhawk_nurs", 1)
		addHeli("vertolet_blackhawk_ptur", 1)
		addHeli("vertolet_apache_ptur", 1)
		addHeli("vertolet_apache_nurs", 1)
		addCar("car_arv_gun", 2)
		addCar("car_arv_40mm_arm", 1)
		addCar("car_arv_40mm_base", 1)
		addCar("car_arv_arm", 2)
		addCar("car_arv_base", 2)
	end,
	missionN3 = function()
		addTank("tank_bradley_base", 3)
		addTank("tank_bradley_arm", 1)
		addTank("tank_bradley_muss", 1)
		addTank("tank_abrams_base", 3)
		addTank("tank_abrams_arm", 1)
		addTank("tank_abrams_muss", 1)
		addTank("tank_m113_40mm_arm2", 1)
		addTank("tank_m113_arm2", 1)
		addTank("tank_m113_missile", 1)
		addTank("tank_m113_base", 3)
		addTank("tank_m163_arm", 2)
		addTank("tank_m163_stinger", 1)
		addTank("tank_paladin", 1) -- W3: M109A6 Paladin where artillery can join the battle group (decision of the user, 2026-11-15)
		addSquad("us_rangers_01", 2)
		addSquad("us_rangers_sniper_01", 2)
		addSquad("wto_fire_support", 2) -- W6: instead of the SMAW and MG teams below (decisions of the user, 2026-11-11, 2026-11-14)
		addSquad("us_infantry_ptur_squad_01", 2)
		addSquad("us_mortar_team_01", 1) -- W3: mortar team of the marines (decision of the user, 2026-11-14)
		addSquad("us_infantry_01", 5)
		-- addSquad("us_mg_team_01", 2)
		-- addSquad("us_smaw_team_01", 2)
		addSquad("us_infantry_pzrk_squad_01", 1)
		addSquad("us_engineer", 2)
		addCar("car_hummer_40mm_arm2", 2)
		addCar("car_hummer_pulemet_arm2", 2)
		addCar("car_hummer_ptur", 1)
		addCar("car_hummer_stinger", 1)
		addCar("car_arv_gun", 2)
		addCar("car_arv_gun_arm", 1)
		addCar("car_arv_40mm_arm", 1)
		addCar("car_arv_40mm_base", 1)
		addCar("car_arv_arm", 2)
		addCar("car_arv_base", 2)
		addCar("car_arv_muss", 1)
		addHeli("vertolet_blackhawk_base", 1)
		addHeli("vertolet_blackhawk_nurs", 1)
		addHeli("vertolet_blackhawk_ptur", 1)
		addHeli("vertolet_apache_ptur", 1)
		addHeli("vertolet_apache_nurs", 1)
		addHeli("vertolet_apache_stinger", 2)
	end,
	mission3c = function()
		-- W0: vehicles - only the stock variant of a family, a small reserve (principle of the user, 2026-11-26; "Clear Sky", decisions of the user, 2026-12-03, 2026-12-04). Vehicles come only with the reinforcement reinf1_3c: tank 1, combat vehicle 1, armoured transport 1, light vehicle 1
		addTank("tank_bradley_base", 1) -- W0: was tank_bradley_base 3, tank_bradley_arm 1, tank_bradley_muss 1
		addTank("tank_abrams_base", 1) -- W0: was tank_abrams_base 3, tank_abrams_arm 1, tank_abrams_muss 1
		addTank("tank_m113_m240", 1) -- W0: was tank_m113_40mm_arm2 1, tank_m113_arm2 1, tank_m113_missile 1, tank_m113_base 3, tank_m163_arm 1, tank_m163_arm2 1, tank_m163_stinger 1 (M163 - in the panel of the M113)
		addSquad("us_rangers_01", 2) -- W0: was 3
		addSquad("us_rangers_sniper_01", 1) -- W0: was 2
		addSquad("wto_fire_support", 2) -- W6: instead of the SMAW and MG teams below (decisions of the user, 2026-11-11, 2026-11-14)
		addSquad("us_infantry_ptur_squad_01", 2)
		addSquad("us_mortar_team_01", 1) -- W3: mortar team of the marines (decision of the user, 2026-11-14)
		addSquad("us_infantry_01", 3) -- W0: was 6
		-- addSquad("us_mg_team_01", 2)
		-- addSquad("us_smaw_team_01", 2)
		addSquad("us_engineer", 2)
		addCar("car_hummer_m240", 1) -- W0: one car for the player (decision of the user, 2026-12-04); was car_hummer_pulemet_arm2 2, car_hummer_40mm_arm2 2, car_hummer_ptur 2
		addCar("car_arv_base", 1) -- W0: was car_arv_gun 1, car_arv_gun_muss 1, car_arv_40mm_arm 1, car_arv_40mm_base 1, car_arv_40mm_muss 1, car_arv_arm 2, car_arv_base 2
	end,
	mission3c2 = function()
		-- W0: vehicles - only the stock variant of a family, a small reserve (principle of the user, 2026-11-26; "Hot reception", decision of the user, 2026-12-05). Vehicles come only with the reinforcements: reinf1_3c2 - armoured transport 1, light vehicle 1; reinf2_3c2 - helicopter 1
		addTank("tank_m113_m240", 1) -- W0: was tank_m113_40mm_arm2 1, tank_m113_arm2 1, tank_m163_base 1, tank_m163_arm 1 (M163 - in the panel of the M113)
		addTank("tank_paladin", 1) -- W3: M109A6 Paladin where artillery can join the battle group (decision of the user, 2026-11-15)
		addCar("car_arv_base", 1) -- W0: was car_arv_arm 2, car_arv_gun 1, car_arv_gun_muss 1
		addSquad("us_rangers_01", 1) -- W0: was 2
		-- addSquad("us_rangers_sniper_01",1) -- W0: no snipers in the shop, the snipers of the landing go to the reserve
		addSquad("wto_fire_support", 1) -- W6: instead of the SMAW and MG teams below (decisions of the user, 2026-11-11, 2026-11-14)
		addSquad("us_infantry_ptur_squad_01", 1) -- W0: was 2
		addSquad("us_mortar_team_01", 1) -- W3: mortar team of the marines (decision of the user, 2026-11-14)
		addSquad("us_infantry_01", 2) -- W0: was 3
		-- addSquad("us_mg_team_01", 1)
		-- addSquad("us_smaw_team_01", 1)
		addSquad("us_engineer",1)
		addCar("car_hummer_m240", 1) -- W0: was car_hummer_pulemet_arm2 1, car_hummer_40mm_arm2 1, car_hummer_ptur 1
		addHeli("vertolet_blackhawk_base", 1) -- W0: was vertolet_blackhawk_ptur 1, vertolet_blackhawk_nurs 1
	end,
	mission_xxx = function()
		-- W0: vehicles - only the stock variant of a family, a small reserve (principle of the user, 2026-11-26; "Revenge of the King", decision of the user, 2026-12-06). The army of the player is the landing (rangers and snipers with a radio) and the reinforcements xxx_reinf1-5
		addTank("tank_m113_m240", 1) -- W0: was tank_m113_40mm_arm2 1, tank_m113_arm2 1, tank_m163_stinger 1, tank_m163_arm2 1, tank_m163_arm 1 (M163 - in the panel of the M113)
		addTank("tank_abrams_base", 1) -- W0: was tank_abrams_arm 1, tank_abrams_base 2
		addTank("tank_bradley_base", 1) -- W0: was tank_bradley_arm 1, tank_bradley_base 2
		addTank("tank_paladin", 1) -- W3: M109A6 Paladin where artillery can join the battle group (decision of the user, 2026-11-15)
		addSquad("us_rangers_01", 2) -- W0: was 3
		addSquad("us_rangers_sniper_01", 1) -- W0: was 2
		addSquad("wto_fire_support", 1) -- W6: instead of the SMAW and MG teams below (decisions of the user, 2026-11-11, 2026-11-14); W0: was 2
		addSquad("us_infantry_ptur_squad_01", 1) -- W0: was 2
		addSquad("us_mortar_team_01", 1) -- W3: mortar team of the marines (decision of the user, 2026-11-14)
		addSquad("us_infantry_01", 3) -- W0: was 5
		-- addSquad("us_mg_team_01", 2)
		-- addSquad("us_smaw_team_01", 2)
		addSquad("us_engineer", 1) -- W0: was 2
		addSquad("us_infantry_pzrk_squad_01", 1) -- W0: was 2
		addCar("car_hummer_m240", 1) -- W0: was car_hummer_40mm_arm2 2, car_hummer_pulemet_arm2 2, car_hummer_ptur 1, car_hummer_stinger 2
		addHeli("vertolet_blackhawk_base", 1) -- W0: was vertolet_blackhawk_nurs 1, vertolet_blackhawk_ptur 1
		addHeli("vertolet_apache_base", 1) -- W0: was vertolet_apache_ptur 1, vertolet_apache_nurs 1
		addCar("car_arv_base", 1) -- W0: was car_arv_gun 1, car_arv_gun_arm 1, car_arv_gun_muss 1, car_arv_40mm_arm 1, car_arv_40mm_base 1, car_arv_40mm_muss 1, car_arv_arm 1, car_arv_base 1, car_arv_muss 1
	end,


	sword12 = function()
		addSquad("us_engineer")
	end,
	sword14 = function()
		addSquad("us_engineer")
	end,
	sword15 = function()
		addSquad("us_engineer")
	end,
	sword16 = function()
		addSquad("us_engineer")
	end,
	sword17 = function()
		addSquad("us_engineer")
	end,
}