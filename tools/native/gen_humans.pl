#!/usr/bin/perl
# W6: generates the fighters of the upgrade system as rows of basis\scripts\species\humans.xml and
# spreads the riflemen with different models over the places of the squads in squads.xml.
#
#   perl tools/native/gen_humans.pl            (run from the repository root)
#
# For every squad family it makes:
#   wto_<family>_rifle<k>   the rifleman of the family with model number k (k = 2, 3...);
#                           model number 1 is the rifleman of the game tables itself;
#   wto_<family>_<weapon>   a support fighter (machine gunner, grenadier, sniper): a copy of the rifleman
#                           with another main weapon, its ammunition and the animation set; the models
#                           of the family are given to the weapons in turn.
# Rows generated earlier are refreshed in place to keep their table indices when the catalog below
# is changed. The same weapon ids live in basis\scripts\lua\wto.lua (WTO.ROLES, WTO.SQUADS) - keep them
# in step. Design: docs\framework\design\upgrade_panel_spec.md, section 2.
use strict;
use warnings;

my $humans_only = @ARGV == 1 && $ARGV[0] eq '--humans-only';
my $HUMANS = 'basis/scripts/species/humans.xml';
my $SQUADS = 'basis/scripts/species/squads.xml';

# family, rifleman whose row is the template, squad, models of the family (the first one is the model
# of the template row), [fixed members], [options]. Options:
#   rifle   the main gun mount of the template row (default $RIFLE_MOUNT);
#   own     the squad has a row of humans.xml for every model already: no wto_<family>_rifle<k> rows are made
#           and its members in squads.xml are left as they are;
#   fighter_models  the models the support fighters take in turn (default: all models of the family).
my @FAMILIES = (
    [ us_infantry => 'us_infantry_01_m16', 'us_infantry_01', [qw(us_infantry_02 us_infantry_01)] ],
    [ us_rangers  => 'us_rangers_01_m4',   'us_rangers_01',  [qw(wt_rangers_02 wt_rangers_01 wt_rangers_03)] ],
    # Unique squads keep the composition of the game (decision of the user, 2026-11-11): the fifth element
    # is the full list of members; only the riflemen differ in models.
    [ us_delta    => 'us_delta_01_m16',    'us_delta_01',    [qw(wt_delta_03 wt_delta_01 wt_delta_02 wt_delta_04)],
      [qw(us_delta_01_m16 wto_us_delta_rifle2 wto_us_delta_rifle3 us_delta_01_barret us_delta_01_m60 us_delta_01_gl)] ],
    # W0: "Pekhota soyuznikov" is five riflemen; a machine gunner and a grenadier come from the panel (decision of
    # the user, 2026-11-17; was three riflemen, the machine gunner eng_infantry_02 and the sniper eng_infantry_03)
    [ uk          => 'eng_infantry_01',    'uk_infantry',    [qw(uk_infantry_01 uk_infantry_02 uk_infantry_03)],
      [qw(eng_infantry_01 wto_uk_rifle2 wto_uk_rifle3 eng_infantry_01 wto_uk_rifle2)] ],
    # The PMC team of W3 (decision of the user, 2026-11-15): six men, each with a model of his own and the M4 by
    # default. Support fighters take their places from the last one, so they get the models of the last places.
    # Since the rework of the PMC (W3, 2026-11-15) the squad is four men (us_pmc_01..04 in squads.xml) with up to one
    # machine gunner and one sniper; the six models and the fighters below stay as they were (the squads on the map
    # "Nit sudby" are six men with the fighters wto_pmc_m16lcu and wto_pmc_m240). All PMC carry the M16 by default
    # since 2026-11-15 (decision of the user; was M4 here, AK-101 in pmc_escort and wto_pmcfs_).
    [ pmc         => 'us_pmc_01',          'us_pmc_team_01', [qw(us_pmc_01 us_pmc_02 us_pmc_03 us_pmc_04 us_pmc_05 us_pmc_06)],
      undef, { own => 1, fighter_models => [qw(us_pmc_06 us_pmc_05 us_pmc_04 us_pmc_03)] } ],
    # W3: "Operativniki ChVK" (decision of the user, 2026-11-16): three riflemen with AK-101 (models: helmet, tan cap,
    # navy cap), up to one machine gunner and one sniper. The fighter models go round by the order of @WEAPONS: with
    # these eight every machine gun (m240 0, m249 1, pkm 9) gets the navy cap of place 3 and every sniper rifle
    # (m24 2, m99 3, svdm 10, m16lcu 11) the tan cap of place 2 - the places the roles take.
    # W3, 2026-11-15: one model per weapon of @WEAPONS (no wrap-around), so the weapons added later keep the rule:
    # machine guns (rpk74m 12) - navy cap, sniper rifles (osv96 13, magnum 14; W3, 2026-11-25: qmf 17) - tan cap;
    # entries 0-11 are the models the eight-model list gave before.
    # Since 2026-11-15 the riflemen carry the M16 (the template us_pmc_escort_ak101 keeps its ID).
    [ pmc_escort  => 'us_pmc_escort_ak101', 'us_pmc_escort_01', [qw(us_pmc_01 us_pmc_05 us_pmc_04)],
      undef, { fighter_models => [qw(us_pmc_04 us_pmc_04 us_pmc_05 us_pmc_05 us_pmc_01 us_pmc_01 us_pmc_01 us_pmc_01
                                                           us_pmc_04 us_pmc_04 us_pmc_05 us_pmc_05
                                                           us_pmc_04 us_pmc_05 us_pmc_05 us_pmc_01 us_pmc_01
                                                           us_pmc_05 us_pmc_05 us_pmc_04)] } ],
    # W3: "Operativniki TsRU" (decision of the user, 2026-11-25): three riflemen of one model (the row us_cia_op_01 is
    # a copy of the Delta rifleman), a sniper, a machine gunner and a grenadier from the panel replace them
    [ cia         => 'us_cia_op_01',       'us_cia_team_01', [qw(us_cia_op_01)] ],
);

# weapon id => [ gun mount, ammunition, existing human whose animation set is used, {options} ]
# options: rifle => 1 - the man keeps the rifle of his family (and its ammunition) as the second weapon
#          stealth => k - W3: a shot gives the man away by the share k of what it adds with the rifle of the template
#                     row: detection_radius_shoot = stay + k * (shoot - stay) of that row
#          optic => 1 - preserve legacy fighter IDs for existing saves.
my @WEAPONS = (
    [ m240  => 'inf_minimi',        'ammo_762x51:500',              'us_infantry_01_minimi', { optic => 1 } ],
    # W3, 2026-11-26: M249 - twice the ammunition of M240
    [ m249  => 'inf_minimi_optics', 'ammo_556:1000',                'us_mg_team_m249',       { optic => 1 } ],
    [ m24   => 'inf_m24',           'ammo_762x51s:120',             'us_rangers_01_m24'      ],
    [ m99   => 'inf_barret',        'ammo_50cal_s2:100',            'us_rangers_sniper_m99'  ],
    [ smaw  => 'inf_bazooka',       'inf_bazooka:6 inf_bazooka2:6', 'us_infantry_01_bazooka' ],
    [ mm1   => 'inf_hand_gl',       'inf_hand_gl:120',              'us_rangers_01_gl',       { rifle => 1 } ],
    [ rpo   => 'inf_rpo',           'inf_rpo:4',                    'us_bunker_trooper_01'   ],
    [ jav   => 'inf_atr',           'inf_atr:4',                    'us_infantry_01_ptur'    ],
    [ sting => 'inf_stinger',       'inf_aam:4',                    'us_infantry_01_pzrk'    ],
    # weapons of W3 (2026-11-14): PKM, SVDM, M16 with a laser designator
    [ pkm    => 'inf_pkm',          'sw_ammo_762x54:500',           'us_infantry_01_minimi',   { optic => 1 } ],
    [ svdm   => 'inf_svdm',         'sw_ammo_762x54s:120',          'us_rangers_sniper_svdm'   ],
    # W3, 2026-12-03 (user): the SDM-R (inf_m16lcu since 2026-11-26) carries only its cartridge, without the close
    # combat ammo_556_s "5.56мм (д)" of the M-16 - a sniper has the ammunition of his rifle and of the auxiliary weapon
    [ m16lcu => 'inf_m16lcu',       'ammo_556:240',                 'us_rangers_sniper_m16lcu' ],
    # weapons of W3 (2026-11-15): RPK-74M, OSV-96, "Magnum", RPG-29; M72 LAW is carried along with the rifle
    [ rpk74m => 'inf_rpkm74',       'sw_ammo_545_rpk:360',          'us_infantry_01_minimi',   { optic => 1 } ],
    [ osv96  => 'inf_osv96',        'sw_ammo_127_s2:100',           'us_rangers_sniper_m99'    ],
    [ magnum => 'inf_magnum',       'wto_ammo_338:120',             'us_rangers_sniper_m24'    ],
    [ rpg29  => 'inf_rpg29',        'sw_inf_bazooka4:6 sw_inf_bazooka5:6', 'us_infantry_01_bazooka' ],
    [ m72    => 'inf_m72',          'wto_m72_heat:5',               'us_infantry_01_bazooka', { rifle => 1 } ],
    # W3, 2026-11-25 (user): sniper rifle Q Mini Fix with a suppressor - a shot gives the man away by 40% of the M-16
    [ qmf    => 'inf_qmf',          'wto_ammo_556_qmf:120',         'us_rangers_sniper_m16lcu', { stealth => 0.4 } ],
    # W1. Новые записи в конце списка сохраняют порядок моделей бойцов.
    [ m21    => 'inf_m21',          'wto_ammo_m21:240',             'us_rangers_sniper_m16lcu' ],
    [ m60    => 'inf_m60',          'ammo_762x51:500',              'us_infantry_01_minimi' ],
    [ m79    => 'wto_inf_m79',     'inf_hand_gl:24',              'us_rangers_01_gl',       { rifle => 1 } ],
    [ m320    => 'wto_inf_m320',     'inf_hand_gl:30',              'us_rangers_01_gl',       { rifle => 1 } ],
);
# The sniper rifles M24, M99, SVDM fire cartridges with a minimum distance of 40 m (decision of the user, 2026-11-14).

# the fire support group: special weapons of its specialist and his auxiliary weapons
# (id => gun mount, ammunition); the squad itself is a copy of the row of $FS_SOURCE in squads.xml.
# Since 2026-11-14 the panel no longer offers jav, sting, m24, m99 to the group, nor jav, sting to grenadiers
# (`legacy` in wto.lua); their rows stay here for the saves that already have such fighters.
my @FS_WEAPONS = qw(smaw mm1 rpo jav sting m240 m249 m24 m99 pkm rpk74m rpg29 m72 m60);      # W3: rpk74m rpg29 m72
my @FS_AUX = ( [ m9 => 'inf_beretta9mm', 'ammo_9mm:75' ], [ mp5 => 'inf_hkmp5', 'ammo_9mm:225' ], [ hk => 'inf_hk41', 'ammo_556:120' ] );
my ($FS_SQUAD, $FS_SOURCE) = ('wto_fire_support', 'us_smaw_team_01');
my @FS_MEMBERS = qw(us_infantry_01_m16 wto_us_infantry_rifle2 wto_fs_smaw_m9);

# Specialists: <prefix><weapon>_<aux> - the template rifleman (his rifle `rifle`; `model` [from, to] replaces his
# model) with a special weapon and an auxiliary one (@FS_AUX).
# W3: the specialist of the PMC fire support group us_pmc_fs_01 (decision of the user, 2026-11-15): the M16
# rifleman of the PMC in the navy cap with any weapon of the roles mg, gl, sn of wto.lua (there the specialist has
# roles = { "mg", "gl", "sn" }); ATGM and MANPADS are left out (`legacy` in wto.lua). A new weapon of these roles
# has to be added to his list. The squad row us_pmc_fs_01 itself is in squads.xml (W3), not made here.
my @FS_GROUPS = (
    { prefix => 'wto_fs_',    template => 'us_infantry_01_m16',  rifle => 'inf_m16', weapons => \@FS_WEAPONS },   # $RIFLE_MOUNT
    { prefix => 'wto_pmcfs_', template => 'us_pmc_escort_ak101', rifle => 'inf_m16', model => [qw(us_pmc_01 us_pmc_04)],
      weapons => [qw(m240 m249 pkm rpk74m smaw mm1 rpo rpg29 m72 m24 m99 svdm m16lcu osv96 magnum qmf m21 m60 m79 m320)] },   # W3: qmf
);

# what is replaced in the template row
my $RIFLE_MOUNT = 'inf_m16';
my $RIFLE_AMMO  = 'ammo_556:240';

sub slurp { open(my $h, '<:raw', $_[0]) or die "$_[0]: $!\n"; local $/; my $t = <$h>; close $h; $t }
sub spit  { open(my $h, '>:raw', $_[0]) or die "$_[0]: $!\n"; print $h $_[1]; close $h }

my $text = slurp($HUMANS);
my $eol = $text =~ /\r\n/ ? "\r\n" : "\n";

# every gun mount and every ammunition must exist in its table (a new weapon may not be carried by anyone yet)
{
    my $mounts = slurp('basis/scripts/species/gun_mounts.xml');
    my $ammunition = slurp('basis/scripts/species/ammunition.xml');
    for my $w (@WEAPONS, @FS_AUX) {
        my (undef, $mount, $ammo, undef, $wopt) = @$w;
        index($mounts, ">$mount</Data>") >= 0 or die "gun mount $mount is not in gun_mounts.xml\n";
        index($mounts, ">wto_${mount}_opt</Data>") >= 0 or die "gun mount wto_${mount}_opt is not in gun_mounts.xml (run gen_guns.pl first)\n"
            if $wopt && $wopt->{optic};                                                         # W3
        for my $item (split / /, $ammo) {
            my ($name) = $item =~ /^([^:]+):\d+$/ or die "ammunition '$item' is not <name>:<count>\n";
            index($ammunition, ">$name</Data>") >= 0 or die "ammunition $name is not in ammunition.xml\n";
        }
    }
}

# the row (from "<Row" up to and including "</Row>") of $$t whose first cell holds $name
sub find_row {
    my ($t, $name) = @_;
    my $k = -1;
    while (1) {
        $k = index($$t, ">$name</Data>", $k + 1);
        die "row of $name not found\n" if $k < 0;
        my $s = rindex($$t, '<Row', $k);
        next if index(substr($$t, $s, $k - $s), '</Data>') >= 0;      # not the first cell
        my $e = index($$t, '</Row>', $k);
        return ($s, $e + length('</Row>') - $s);
    }
}

# Number of the last row of the first table. The loader of the game puts the cells by row numbers (in turn or
# from ss:Index of <Row>) without checking the bounds (memo, section 2), so the numbers must grow.
sub last_row_number {
    my ($t, $file) = @_;
    my $table = substr($t, 0, index($t, '</Table>'));
    my ($n, $prev) = (0, 0);
    while ($table =~ /<Row\b([^>]*)>/g) {
        my $attr = $1;
        $n = ($attr =~ /ss:Index="(\d+)"/) ? $1 : $n + 1;
        die "$file: row numbers do not grow (row $n after row $prev) - move ss:Index of the row below the insertion\n"
            if $n <= $prev;
        $prev = $n;
    }
    return $n;
}

# ss:ExpandedRowCount of the first table: never below the last row
sub fix_row_count {
    my ($t, $file) = @_;
    my $last = last_row_number($$t, $file);
    $$t =~ s/(ss:ExpandedRowCount=")(\d+)(")/$1 . ($2 > $last ? $2 : $last) . $3/e or die "$file: no ss:ExpandedRowCount\n";
    return $last;
}

# W3, 2026-11-25: column numbers of humans.xml by the header (first row), for the option `stealth`
my %HCOL;
{
    my $hs = index($text, '<Row');
    my $hrow = substr($text, $hs, index($text, '</Row>', $hs) - $hs);
    my $col = 0;
    while ($hrow =~ /<Cell\b([^>]*?)(?:\/>|>(.*?)<\/Cell>)/gs) {
        my ($attr, $inner) = ($1, $2);
        $col = ($attr =~ /ss:Index="(\d+)"/) ? $1 : $col + 1;
        next unless defined $inner && $inner =~ /<Data[^>]*>([^<]*)<\/Data>/;
        $HCOL{$1} = $col unless exists $HCOL{$1};
    }
    for (qw(detection_radius_stay detection_radius_shoot)) { die "humans.xml: no column $_\n" unless $HCOL{$_} }
}

# W3, 2026-11-25: the option `stealth` of @WEAPONS - detection_radius_shoot = stay + k * (shoot - stay) of the row
sub stealth {
    my ($row, $k) = @_;
    my ($col, %value) = (0);
    while ($row =~ /<Cell\b([^>]*?)(?:\/>|>(.*?)<\/Cell>)/gs) {
        my ($attr, $inner) = ($1, $2);
        $col = ($attr =~ /ss:Index="(\d+)"/) ? $1 : $col + 1;
        $value{$col} = $1 if defined $inner && $inner =~ /<Data[^>]*>([^<]*)<\/Data>/;
    }
    my ($stay, $shoot) = map { $value{ $HCOL{$_} } } qw(detection_radius_stay detection_radius_shoot);
    for ($stay, $shoot) { die "detection radius '" . ($_ // '') . "' is not a number\n" unless defined($_) && /^\d+(?:\.\d+)?$/ }
    my $new = int($stay + $k * ($shoot - $stay) + 0.5);
    ($col, my $done) = (0, 0);
    $row =~ s{(<Cell\b([^>]*?)(?:/>|>(.*?)</Cell>))}{
        my ($cell, $attr) = ($1, $2);
        $col = ($attr =~ /ss:Index="(\d+)"/) ? $1 : $col + 1;
        $done = 1 if $col == $HCOL{detection_radius_shoot} && $cell =~ s/(<Data[^>]*>)[^<]*(<\/Data>)/$1$new$2/;
        $cell
    }gse;
    die "no cell detection_radius_shoot\n" unless $done;
    return $row;
}

# W3, 2026-11-26: the option `optic` of @WEAPONS - the legacy alias of a fighter row;
# its name is <name>o unless given
sub optic_copy {
    my ($row, $name, $mount, $new) = @_;
    $new = "${name}o" unless defined $new;
    $row =~ s/>\Q$name\E<\/Data>/>$new<\/Data>/ or die "name of $name\n";
    # Compatibility IDs use the normal item so drops keep their native metadata.
    return $row;
}

# Build the new rows
my @rows;
my %riflemen;                                           # family => names of its riflemen, by model number
for my $fam (@FAMILIES) {
    my ($family, $rifleman, $squad, $models, undef, $opt) = @$fam;
    $opt ||= {};
    my $rifle = $opt->{rifle} || $RIFLE_MOUNT;
    my $fighter_models = $opt->{fighter_models} || $models;
    my ($s, $len) = find_row(\$text, $rifleman);
    my $template = substr($text, $s, $len);
    index($template, ">$rifle ") >= 0       or die "$rifleman: main gun mount is not $rifle\n";
    index($template, ">$RIFLE_AMMO ") >= 0  or die "$rifleman: main ammunition is not $RIFLE_AMMO\n";
    $template =~ /scripts\/species\/animations_\w+\.txt/ or die "$rifleman: no animation set\n";
    index($template, ">$models->[0]</Data>") >= 0 or die "$rifleman: model is not $models->[0]\n";
    for my $model (@$models) {                          # the rows of the family's own riflemen must exist
        find_row(\$text, $model) if $opt->{own};
    }

    # riflemen with the other models
    $riflemen{$family} = [$rifleman];
    for my $k (2 .. scalar @$models) {
        last if $opt->{own};
        my $row = $template;
        my $name = "wto_${family}_rifle$k";
        $row =~ s/>\Q$rifleman\E<\/Data>/>$name<\/Data>/ or die "name of $rifleman\n";
        $row =~ s/>\Q$models->[0]\E<\/Data>/>$models->[$k - 1]<\/Data>/ or die "model of $rifleman\n";
        push @rows, $row;
        push @{ $riflemen{$family} }, $name;
    }

    # support fighters; the models go round by weapon
    my $n = 0;
    for my $w (@WEAPONS) {
        my ($id, $mount, $ammo, $source, $wopt) = @$w;
        my ($ss, $slen) = find_row(\$text, $source);
        my ($anim) = substr($text, $ss, $slen) =~ /(scripts\/species\/animations_\w+\.txt)/
            or die "$source: no animation set\n";
        ($mount, $ammo) = ("$mount $rifle", "$ammo $RIFLE_AMMO") if $wopt && $wopt->{rifle};    # W3: keeps his rifle

        my $model = $fighter_models->[$n++ % scalar @$fighter_models];
        my $row = $template;
        $row =~ s/>\Q$rifleman\E<\/Data>/>wto_${family}_$id<\/Data>/ or die "name of $rifleman\n";
        $row =~ s/>\Q$models->[0]\E<\/Data>/>$model<\/Data>/ or die "model of $rifleman\n";
        $row =~ s/>\Q$rifle\E />$mount / or die "mount in $rifleman\n";
        $row =~ s/>\Q$RIFLE_AMMO\E />$ammo / or die "ammo in $rifleman\n";
        $row =~ s/scripts\/species\/animations_\w+\.txt/$anim/ or die "animations in $rifleman\n";
        $row = stealth($row, $wopt->{stealth}) if $wopt && $wopt->{stealth};                  # W3
        push @rows, $row;
        push @rows, optic_copy($row, "wto_${family}_$id", $mount) if $wopt && $wopt->{optic};   # W3
    }
}

# 2a. the specialists (@FS_GROUPS): the fire support group of the marines (squad wto_fire_support), wto_fs_<weapon>_<aux>,
# and since W3 (2026-11-15) the PMC group (us_pmc_fs_01), wto_pmcfs_<weapon>_<aux>. The same ids live in wto.lua
# (WTO.SPECIAL_WEAPONS, WTO.ROLES, WTO.AUX).
for my $g (@FS_GROUPS) {
    my ($rifleman, $rifle) = ($g->{template}, $g->{rifle});
    my ($s, $len) = find_row(\$text, $rifleman);
    my $template = substr($text, $s, $len);
    index($template, ">$rifle ") >= 0 or die "$rifleman: main gun mount is not $rifle\n";
    if ($g->{model}) {
        my ($from, $to) = @{ $g->{model} };
        $template =~ s/>\Q$from\E<\/Data>/>$to<\/Data>/ or die "$rifleman: model is not $from\n";
    }
    my %weapon = map { $_->[0] => $_ } @WEAPONS;
    for my $id (@{ $g->{weapons} }) {
        my (undef, $mount, $ammo, $source, $wopt) = @{ $weapon{$id} or die "unknown weapon $id\n" };
        my ($ss, $slen) = find_row(\$text, $source);
        my ($anim) = substr($text, $ss, $slen) =~ /(scripts\/species\/animations_\w+\.txt)/ or die "$source: no animation set\n";
        ($mount, $ammo) = ("$mount $rifle", "$ammo $RIFLE_AMMO") if $wopt && $wopt->{rifle};   # W3: keeps his rifle
        for my $aux (@FS_AUX) {
            my ($aid, $amount, $aammo) = @$aux;
            my $row = $template;
            $row =~ s/>\Q$rifleman\E<\/Data>/>$g->{prefix}${id}_$aid<\/Data>/ or die "name of $rifleman\n";
            $row =~ s/>\Q$rifle\E />$mount $amount / or die "mount in $rifleman\n";
            my ($atype) = $aammo =~ /^([^:]+):/;
            my $all = ($ammo =~ /(?:^| )\Q$atype\E:/) ? $ammo : "$ammo $aammo";     # the same ammunition is not listed twice
            $row =~ s/>\Q$RIFLE_AMMO\E />$all / or die "ammo in $rifleman\n";
            $row =~ s/scripts\/species\/animations_\w+\.txt/$anim/ or die "animations in $rifleman\n";
            $row = stealth($row, $wopt->{stealth}) if $wopt && $wopt->{stealth};              # W3
            push @rows, $row;
            push @rows, optic_copy($row, "$g->{prefix}${id}_$aid", $mount, "$g->{prefix}${id}o_$aid")      # W3
                if $wopt && $wopt->{optic};
        }
    }
}

my (%pending, @ids);
for my $row (@rows) {
    my ($id) = $row =~ /<Data[^>]*>([^<]+)<\/Data>/ or die "missing human id\n";
    die "duplicate human $id\n" if exists $pending{$id};
    push @ids, $id;
    $pending{$id} = $row;
}
# Update by sysname before appending new rows. Tagged scenario copies keep their positions.
my $removed = 0;
my $pos = 0;
while ((my $s = index($text, '<Row', $pos)) >= 0) {
    my $e = index($text, '</Row>', $s);
    last if $e < 0;
    $e += length('</Row>');
    my $row = substr($text, $s, $e - $s);
    my ($first) = $row =~ /<Data[^>]*>(.*?)<\/Data>/s;
    # W3: a name with "__" is a fixed copy of a prototype with tags made by hand (the PMC squads on the map
    # "Nit sudby", tools\editor\spawn_squad_proto.pl), not a generated row: it stays
    if (defined $first && $first =~ /^wto_/ && index($first, '__') < 0) {
        if (exists $pending{$first}) {
            my $new = delete $pending{$first};
            substr($text, $s, $e - $s) = $new;
            $pos = $s + length($new);
            next;
        }
        my $ws = $s;                                    # take the indentation and the line end before the row too
        $ws-- while $ws > 0 && substr($text, $ws - 1, 1) =~ /[ \t\r\n]/;
        substr($text, $ws, $e - $ws) = '';
        $removed++;
        $pos = $ws;
    } else {
        $pos = $e;
    }
}

@rows = map { $pending{$_} } grep { exists $pending{$_} } @ids;
my $table_end = index($text, '</Table>');
die "no </Table>\n" if $table_end < 0;
my $last_row = rindex($text, '</Row>', $table_end);
die "no rows\n" if $last_row < 0;
$last_row += length('</Row>');
substr($text, $last_row, 0) = join('', map { $eol . '   ' . $_ } @rows);

my $count = fix_row_count(\$text, $HUMANS);
spit($HUMANS, $text);
printf "humans.xml: removed %d old rows, added %d rows; rows in the table: %d\n", $removed, scalar(@rows), $count;

exit 0 if $humans_only;

# squads.xml: the riflemen of every squad take the models in turn
my $squads = slurp($SQUADS);
for my $fam (@FAMILIES) {
    my ($family, $rifleman, $squad, $models, $fixed, $opt) = @$fam;
    my @names = @{ $riflemen{$family} };
    my ($s, $len) = find_row(\$squads, $squad);
    if ($opt && $opt->{own}) {                          # the members stay as they are in the table
        printf "squads.xml: %s - own riflemen, not changed\n", $squad;
        next;
    }
    my $row = substr($squads, $s, $len);
    my $place = 0;
    my $first = 1;
    $row =~ s{(<Data ss:Type="String">)([^<]*)(</Data>)}{
        my ($a, $value, $z) = ($1, $2, $3);
        if ($first) { $first = 0; }                                         # the name of the squad
        elsif ($fixed) {                                                    # the cells after the name are the members
            if ($place < @$fixed) { $value = $fixed->[$place]; $place++; }
        }
        elsif ($value =~ /^(?:\Q$rifleman\E(?::.*)?|wto_\Q$family\E_rifle\d+)$/) {
            $value = $names[$place % scalar @names];
            $place++;
        }
        $a . $value . $z
    }ge;
    die "$squad: no riflemen found\n" unless $place;
    substr($squads, $s, $len) = $row;
    printf "squads.xml: %s - %d riflemen, %d models\n", $squad, $place, scalar @names;
}

# 5. squads.xml: the fire support group - a copy of the row of $FS_SOURCE with its own name and members
{
    my $at = index($squads, ">$FS_SQUAD</Data>");
    if ($at >= 0) {                                      # the row generated earlier
        my $s = rindex($squads, '<Row', $at);
        my $e = index($squads, '</Row>', $at) + length('</Row>');
        my $ws = $s;
        $ws-- while $ws > 0 && substr($squads, $ws - 1, 1) =~ /[ \t\r\n]/;
        substr($squads, $ws, $e - $ws) = '';
    }
    my ($s, $len) = find_row(\$squads, $FS_SOURCE);
    my $row = substr($squads, $s, $len);
    my $n = -1;
    $row =~ s{(<Data ss:Type="String">)([^<]*)(</Data>)}{
        my ($a, $value, $z) = ($1, $2, $3);
        if ($n < 0) { $value = $FS_SQUAD } elsif ($n < @FS_MEMBERS) { $value = $FS_MEMBERS[$n] }
        $n++;
        $a . $value . $z
    }ge;
    my $ws = $s;
    $ws-- while $ws > 0 && substr($squads, $ws - 1, 1) =~ /[ \t\r\n]/;
    substr($squads, $s + $len, 0) = substr($squads, $ws, $s - $ws) . $row;
    my $count = fix_row_count(\$squads, $SQUADS);
    printf "squads.xml: %s added after %s; rows in the table: %d\n", $FS_SQUAD, $FS_SOURCE, $count;
}
spit($SQUADS, $squads);
