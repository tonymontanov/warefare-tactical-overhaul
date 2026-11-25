#!/usr/bin/perl
# W6: generates the assault rifles with an optical sight as rows of basis\scripts\species\guns.xml and
# gun_mounts.xml.
#
#   perl tools/native/gen_guns.pl            (run from the repository root)
#
# For every rifle of the list a copy named wto_<rifle>_opt is made: the same weapon with less scattering
# of bullets (columns 13 and 14 of guns.xml: bullet_scattering and penalty_bullet_scattering). The game
# itself tells M249 with optics from M240 the same way. A gun mount of the same name carries the copy.
# Rows generated earlier are removed first, so the script can be run again. The panel (wto.lua, slot
# "sight") replaces the rifle mount of the riflemen by wto_<rifle>_opt.
use strict;
use warnings;
use utf8;

my $GUNS   = 'basis/scripts/species/guns.xml';
my $MOUNTS = 'basis/scripts/species/gun_mounts.xml';
my @RIFLES = qw(inf_m16 inf_m4 inf_hk41 inf_ak101);   # the options of the slot "rifle" in wto.lua
# W3, 2026-11-26 (user): the machine guns get optics too - mounts of WTO.OPTIC_MG in wto.lua (M240, M249, PKM, RPK-74M);
# their gunners with optics are the fighters <id>o of tools/native/gen_humans.pl (option `optic`)
my @MGS = qw(inf_minimi inf_minimi_optics inf_pkm inf_rpkm74);
my $FACTOR = 0.8;                             # scattering of the copy relative to the rifle
my $SUFFIX = ' с оптикой';
# W3, 2026-11-17 (user): the copy with optics may have its own model (column 22 "mesh"); otherwise the rifle's one
my %MESH = (inf_m16 => 'models/other/m16lcu.mld', inf_m4 => 'models/other/m4lcu.mld',
    # W3, 2026-11-26: the models with a scope added by D:/Games/_wto_tools/w3_weapons/make_optics.py
    inf_hk41 => 'models/other/wto_hk41_opt.mld', inf_ak101 => 'models/other/wto_ak74m_opt.mld',
    inf_minimi => 'models/other/wto_m240_opt.mld', inf_minimi_optics => 'models/other/wto_m249_opt.mld',
    inf_pkm => 'models/other/wto_pkm_opt.mld', inf_rpkm74 => 'models/other/wto_rpk74_opt.mld');

sub slurp { open(my $h, '<:raw', $_[0]) or die "$_[0]: $!\n"; local $/; my $t = <$h>; close $h; $t }
sub spit  { open(my $h, '>:raw', $_[0]) or die "$_[0]: $!\n"; print $h $_[1]; close $h }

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

sub remove_generated {
    my ($t) = @_;
    my ($removed, $pos) = (0, 0);
    while ((my $s = index($$t, '<Row', $pos)) >= 0) {
        my $e = index($$t, '</Row>', $s);
        last if $e < 0;
        $e += length('</Row>');
        my ($first) = substr($$t, $s, $e - $s) =~ /<Data[^>]*>(.*?)<\/Data>/s;
        if (defined $first && $first =~ /^wto_inf_/) {
            my $ws = $s;
            $ws-- while $ws > 0 && substr($$t, $ws - 1, 1) =~ /[ \t\r\n]/;
            substr($$t, $ws, $e - $ws) = '';
            $removed++;
            $pos = $ws;
        } else { $pos = $e }
    }
    $removed;
}

# changes the data of the cells of a row; %$change: column number => sub(old value) -> new value
sub edit_cells {
    my ($row, $change) = @_;
    my $col = 0;
    my %done;
    $row =~ s{(<Cell\b([^>]*?)(?:/>|>(.*?)</Cell>))}{
        my ($cell, $attr) = ($1, $2);
        $col = ($attr =~ /ss:Index="(\d+)"/) ? $1 : $col + 1;
        if (my $f = $change->{$col}) {
            $cell =~ s{(<Data[^>]*>)([^<]*)(</Data>)}{ $done{$col} = 1; $1 . $f->($2) . $3 }e;
        }
        $cell
    }gse;
    for my $c (keys %$change) { die "column $c not found in a row\n" unless $done{$c} }
    $row;
}

# ss:ExpandedRowCount of the first table must not be less than the number of its rows
sub fix_count {
    my ($t) = @_;
    my $count = () = substr($$t, 0, index($$t, '</Table>')) =~ /<Row[ >]/g;
    $$t =~ s/(ss:ExpandedRowCount=")(\d+)(")/$1 . ($2 > $count ? $2 : $count) . $3/e or die "no ss:ExpandedRowCount\n";
    $count;
}

sub indent_before {
    my ($t, $s) = @_;
    my $ws = $s;
    $ws-- while $ws > 0 && substr($$t, $ws - 1, 1) =~ /[ \t\r\n]/;
    substr($$t, $ws, $s - $ws);
}

my $suffix = $SUFFIX; utf8::encode($suffix);
my $scale = sub { my $v = $_[0]; $v =~ /^\d+(\.\d+)?$/ or die "scattering '$v' is not a number\n"; int($v * $FACTOR + 0.5) };

my $guns = slurp($GUNS);
my $removed = remove_generated(\$guns);
for my $rifle (@RIFLES, @MGS) {                        # W3: @MGS
    my ($s, $len) = find_row(\$guns, $rifle);
    my $row = edit_cells(substr($guns, $s, $len), {
        1 => sub { "wto_${rifle}_opt" }, 2 => sub { $_[0] . $suffix }, 13 => $scale, 14 => $scale,
        ($MESH{$rifle} ? (22 => sub { $MESH{$rifle} }) : ()) });   # W3
    substr($guns, $s + $len, 0) = indent_before(\$guns, $s) . $row;
}
my $count = fix_count(\$guns);
spit($GUNS, $guns);
printf "guns.xml: removed %d old rows, added %d; rows in the table: %d\n", $removed, scalar(@RIFLES) + scalar(@MGS), $count;

my $mounts = slurp($MOUNTS);
$removed = remove_generated(\$mounts);
for my $rifle (@RIFLES, @MGS) {                        # W3: @MGS
    my ($s, $len) = find_row(\$mounts, $rifle);
    my $row = edit_cells(substr($mounts, $s, $len), { 1 => sub { "wto_${rifle}_opt" }, 2 => sub { "wto_${rifle}_opt" } });
    substr($mounts, $s + $len, 0) = indent_before(\$mounts, $s) . $row;
}
$count = fix_count(\$mounts);
spit($MOUNTS, $mounts);
printf "gun_mounts.xml: removed %d old rows, added %d; rows in the table: %d\n", $removed, scalar(@RIFLES) + scalar(@MGS), $count;
