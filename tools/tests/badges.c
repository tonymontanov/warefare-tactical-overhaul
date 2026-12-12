/* Isolated hover-icon test. Run through badges.ps1, never in the game. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "md5.h"
#define DYN_NAME_MAX 256
#define wto_logf printf
#include "badges.h"

static void check_hover(FILE *out, const char *name, const char *original)
{
    unsigned char src[HOVER_BYTES], dst[HOVER_BYTES];
    char path[160];
    int i, row, x;
    const char *pic=hover_picture(name,original);
    assert(pic && strlen(pic)==15 && pic==hover_picture(name,original));
    for (i=0;i<3;i++) {
        FILE *fp;
        int left=0, logo=0, right=0;
        sprintf(path,CARD_ROOT "%s%s.tga",original,hover_suffix[i]);
        fp=fopen(path,"rb");
        assert(fp && badge_read(fp,src,60,60));
        fclose(fp);
        sprintf(path,CARD_ROOT "%s%s.tga",pic,hover_suffix[i]);
        fp=fopen(path,"rb");
        assert(fp && badge_read(fp,dst,60,60));
        fclose(fp);
        assert(memcmp(src,dst,HOVER_BYTES)!=0);
        /* BGRA, bottom row first. The logo can scale, but both gutters
         * must stay transparent and badges must clear the health strip. */
        for (row=0;row<60;row++) for (x=0;x<60;x++) {
            unsigned char alpha=dst[18+4*(row*60+x)+3];
            if ((10<=x && x<=12) || (47<=x && x<=49)) assert(!alpha);
            if (x<10 || x>=50) {
                if (row<8) assert(!alpha);
                if (x<10) left+=!!alpha;
                else right+=!!alpha;
            } else if (alpha) logo++;
        }
        assert(left && right && logo);
    }
    fprintf(out,"%s\t%s\n",original,pic);
}

int main(void)
{
    const char *test="us_pmc_team_01__h121__v73__a110__s110__c530__b0__x200__rinf_m16__twto_inf_ak101_opt__m3__twto_pmc_osv96__m4__twto_pmc_rpk74m";
    char base[CARD_BASE];
    FILE *f;
    assert(!card_classify("us_pmc_team_01",base));
    assert(!card_classify("../other__h110",base));
    assert(!card_classify("unit__c300",base));
    assert(card_classify("us_pmc_team_01__h110__b0__x200",base)==BADGE_MEDIC);
    assert(card_classify("us_pmc_team_01__rinf_m16__twto_inf_m16_opt",base)==BADGE_SIGHT);
    assert(card_classify(test,base)==(BADGE_ARMOR|BADGE_PACK|BADGE_VIEW|BADGE_SIGHT|BADGE_MEDIC|BADGE_TEAM|BADGE_LOADOUT));
    assert(!hover_picture("us_pmc_team_01",HOVER_PREFIX "pwc"));
    assert(!hover_picture(test,"UnitTypeIcon/pwc"));
    assert(!hover_picture(test,HOVER_PREFIX "..\\UnitTypeIcon\\pwc"));
    assert(!hover_picture(test,HOVER_PREFIX "partial"));
    f=fopen("hover.tsv","w");
    assert(f);
    check_hover(f,test,HOVER_PREFIX "pwc");
    check_hover(f,"us_delta__h110__x200__s110",HOVER_PREFIX "delta");
    fclose(f);
    puts("\nNative badges OK");
    return 0;
}
