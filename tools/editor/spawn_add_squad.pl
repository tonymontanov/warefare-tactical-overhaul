#!/usr/bin/perl
# Places a new squad on a map (.spawn): the record of the squad and one record per man, as the map editor writes them.
#
#   perl spawn_add_squad.pl [-n] <file.spawn> <prototype> <x> <y> <z> [field=value ...]
#     -n        show what would be added, write nothing
#     prototype a row of squads.xml; may be a name of the upgrade panel, <base>__<tag>__... (as in spawn_squad_proto.pl)
#     x y z     position of the squad; the men stand in a row 3 m in front of it, 2.5 m apart
#     fields    of the squad record: team (usa), group_name (""), name (""), ai_type (script), behavior_mode (normal),
#               level (0: not set; N - threshold N-1 of the profile of exp_levels: 1 Новобранец, 2 Способный,
#               3 Опытный, 4 Эксперт, 5 Ветеран, 6 Элита), reserve (false; garrison, reserve - see spawn_set_pool.pl),
#               passive_recharge (true), patrol_zones ("")
#
# Example (map «Оазис»: two experienced ranger squads wait at the map edge, neutral to everybody, until the trigger
# spawn_heli gives them to the player - a_changeGroupTeam(usa, heli_infantry_01) - and puts them into a Black Hawk):
#   perl spawn_add_squad.pl D:\Games\Warfare\basis\spawns\mission3a.spawn us_rangers_01__c360__m2__twto_us_rangers_m24__m3__twto_us_rangers_smaw__m4__twto_us_rangers_smaw__m5__twto_us_rangers_m240__m6__twto_us_rangers_m240 338 600 24.6 team=abandoned group_name=heli_infantry_01 level=3 reserve=reserve
#
# Why: a trigger cannot give experience to a squad it spawns (no such parameter or action), a squad placed on the map
# has the field level. The vanilla way to bring such a squad in the middle of a mission is a squad of the side
# "abandoned" (neutral to all sides, forces_relations.xml) placed far from the fighting and handed over by
# a_changeGroupTeam - the Delta squads of the helicopters of missionN2 (level 6).
#
# Records: as written by the map editor of the mod (mission3a.spawn, 2026-11). A man: script_id, is_passable, position,
# team, squad_id, orientation; the squad after its men: script_id, position, orientation, trailer_link_id,
# tractor_link_id, squad_id, team, ai_type, behavior_mode, group_name, level, name, passive_recharge, patrol_zones,
# reserve. squad_id and trailer_link_id are new numbers not used in the file. The records are added at the end and the
# number of records in the header grows; the format has no table of offsets (spawn_squad_proto.pl). The file is checked
# by parsing it again.
use strict; use warnings;

my $dry = 0;
if (@ARGV && $ARGV[0] eq '-n') { $dry = 1; shift @ARGV }
die "usage: perl spawn_add_squad.pl [-n] <file.spawn> <prototype> <x> <y> <z> [field=value ...]\n" unless @ARGV >= 5;
my ($file, $proto, $x, $y, $z, @opts) = @ARGV;
die "bad prototype name: $proto\n" unless $proto =~ /^[A-Za-z0-9_]+$/;
for ($x, $y, $z) { die "bad coordinate: $_\n" unless /^-?\d+(\.\d+)?$/ }
my %f = (team => 'usa', group_name => '', name => '', ai_type => 'script', behavior_mode => 'normal', level => 0,
         reserve => 'false', passive_recharge => 'true', patrol_zones => '');
for (@opts) {
    my ($k, $v) = /^([a-z_]+)=(.*)$/ or die "option must be <field>=<value>: $_\n";
    die "unknown field $k\n" unless exists $f{$k};
    $f{$k} = $v;
}
die "level must be 0..6\n" unless $f{level} =~ /^[0-6]$/;
die "reserve must be garrison, reserve, false or none\n" unless $f{reserve} =~ /^(garrison|reserve|false|none)$/;

# ---- squads.xml / humans.xml: the men of the prototype (the same rules as spawn_squad_proto.pl)
(my $here = $0) =~ s/[^\\\/]+$//;
my $squads = "${here}../../basis/scripts/species/squads.xml";
open(my $sx, '<:raw', $squads) or die "$squads: $!\n";
my %rows;
{ local $/ = '</Row>';
  while (my $row = <$sx>) {
      my @cells = $row =~ /<Data[^>]*>([^<]*)</g;
      $rows{$cells[0]} = [ @cells ] if @cells;
  } }
close $sx;
(my $base = $proto) =~ s/__.*//;
die "base squad $base is not in squads.xml\n" unless $rows{$base};
die "$proto is not a row of squads.xml: the map editor would not know it and the engine would replace it\n" unless $rows{$proto};
my $humans = "${here}../../basis/scripts/species/humans.xml";
open(my $hx, '<:raw', $humans) or die "$humans: $!\n";
my %human;
{ local $/ = '</Row>';
  while (my $row = <$hx>) { my ($n) = $row =~ /<Data[^>]*>([^<]*)</; $human{$n} = 1 if defined $n } }
close $hx;
my @members = grep { defined $_ && $human{$_} } @{ $rows{$base} }[1 .. 12];
die "no members found for $base\n" unless @members;
my @tags = split /__/, $proto; shift @tags;
for (my $i = 0; $i < $#tags; $i++) {
    if ($tags[$i] =~ /^m(\d+)$/ && $tags[$i + 1] =~ /^t(.+)$/) {
        my ($place) = $tags[$i] =~ /^m(\d+)$/;
        my ($man) = $tags[$i + 1] =~ /^t(.+)$/;
        die "member $place: there are only " . scalar(@members) . " men in $base\n" if $place < 1 || $place > @members;
        die "member $place: $man is not in humans.xml\n" unless $human{$man};
        $members[$place - 1] = $man;
        $i++;
    }
}
my $pass = '';
for (my $i = 0; $i < @tags; $i++) {
    if ($tags[$i] =~ /^m/ && $i + 1 < @tags && $tags[$i + 1] =~ /^t/) { $i++; next }
    next if $tags[$i] =~ /^c/ || $tags[$i] =~ /^b[0-2]$/;
    $pass .= "__$tags[$i]";
}
if ($pass ne '') {
    $_ .= $pass for @members;
    for (@members) { warn "WARNING: $_ is not a row of humans.xml: the game builds it (wto.dll), the map editor will not know it\n" unless $human{$_} }
}

# ---- .spawn
open(my $fh, '<:raw', $file) or die "$file: $!\n";
my $data = do { local $/; <$fh> };
close $fh;

sub parse {
    my ($d) = @_;
    my $count = unpack('V', substr($d, 4, 4));
    my $p = 8;
    my @recs;
    my $field;
    $field = sub {
        my ($p, $fields) = @_;
        my $e = index($d, "\0", $p);
        die "broken field at $p\n" if $e < 0;
        my $name = substr($d, $p, $e - $p);
        $p = $e + 1;
        my $t = unpack('V', substr($d, $p, 4));
        $p += 4;
        if ($t == 0 || $t == 1) {
            $fields->{$name} = { type => $t, value => unpack($t ? 'f<' : 'V', substr($d, $p, 4)) } if $fields;
            $p += 4;
        } elsif ($t == 2) {
            my $zz = index($d, "\0", $p);
            die "broken string at $p\n" if $zz < 0;
            $fields->{$name} = { type => 2, value => substr($d, $p, $zz - $p) } if $fields;
            $p = $zz + 1;
        } elsif ($t == 4) {
            my $k = unpack('V', substr($d, $p, 4));
            $p += 4;
            my %sub;
            $p = $field->($p, \%sub) for 1 .. $k;
            $fields->{$name} = { type => 4, value => \%sub } if $fields;
        } else { die "unknown field type $t at $p\n" }
        return $p;
    };
    while ($p < length $d) {
        die "no record at $p\n" unless substr($d, $p, 8) eq "\0\0\0\0DTA\0";
        $p += 8;
        my $k = unpack('V', substr($d, $p, 4));
        $p += 4;
        my %fields;
        $p = $field->($p, \%fields) for 1 .. $k;
        push @recs, \%fields;
    }
    die "parsed past the end of the file\n" if $p != length $d;
    die "header says $count records, the file has " . scalar(@recs) . "\n" if $count != @recs;
    return \@recs;
}

my $recs = parse($data);
my %used;
for my $r (@$recs) {
    for my $k (qw(squad_id trailer_link_id tractor_link_id entity_id)) { $used{$r->{$k}{value}} = 1 if $r->{$k} && $r->{$k}{type} == 0 }
}
if ($f{group_name} ne '') {
    my @same = grep { $_->{group_name} && $_->{group_name}{value} eq $f{group_name} } @$recs;
    warn "WARNING: group $f{group_name} already has " . scalar(@same) . " unit(s) on the map\n" if @same;
}
if ($f{name} ne '') {
    die "name $f{name} is already used on the map\n" if grep { $_->{name} && $_->{name}{value} eq $f{name} } @$recs;
}
sub fresh { my $v; do { $v = 1000000 + int(rand(4000000000)) } while $used{$v}; $used{$v} = 1; return $v }
my $squadId = fresh();
my $linkId = fresh();

sub s_ { my ($n, $v) = @_; return "$n\0" . pack('V', 2) . "$v\0" }
sub i_ { my ($n, $v) = @_; return "$n\0" . pack('V', 0) . pack('V', $v) }
sub f_ { my ($n, $v) = @_; return "$n\0" . pack('V', 1) . pack('f<', $v) }
sub st { my ($n, @fields) = @_; return "$n\0" . pack('V', 4) . pack('V', scalar @fields) . join('', @fields) }
sub rec { my (@fields) = @_; return pack('V', 0) . "DTA\0" . pack('V', scalar @fields) . join('', @fields) }
my @orient = (f_('x', 0), f_('y', 0), f_('z', 0), f_('w', 1));

my $add = '';
my $n = @members;
for my $i (0 .. $#members) {
    my $mx = $x + ($i - ($n - 1) / 2) * 2.5;
    $add .= rec(s_('script_id', "scripts/species/humans.txt#$members[$i]"), s_('is_passable', 'true'),
                st('position', f_('x', $mx), f_('y', $y + 3), f_('z', $z)), s_('team', $f{team}),
                i_('squad_id', $squadId), st('orientation', @orient));
    printf "  man %d: %s at %.1f %.1f\n", $i + 1, $members[$i], $mx, $y + 3;
}
$add .= rec(s_('script_id', "scripts/species/squads.txt#$proto"), st('position', f_('x', $x), f_('y', $y), f_('z', $z)),
            st('orientation', @orient), i_('trailer_link_id', $linkId), i_('tractor_link_id', 0), i_('squad_id', $squadId),
            s_('team', $f{team}), s_('ai_type', $f{ai_type}), s_('behavior_mode', $f{behavior_mode}),
            s_('group_name', $f{group_name}), i_('level', $f{level}), s_('name', $f{name}),
            s_('passive_recharge', $f{passive_recharge}), s_('patrol_zones', $f{patrol_zones}), s_('reserve', $f{reserve}));
print "  squad $proto at $x $y $z, squad_id $squadId: " . join(', ', map { "$_=$f{$_}" } sort keys %f) . "\n";

my $out = $data . $add;
substr($out, 4, 4) = pack('V', @$recs + $n + 1);
my $check = parse($out);
die "check failed: number of records\n" if @$check != @$recs + $n + 1;
my @men = grep { $_->{squad_id} && $_->{squad_id}{value} == $squadId && $_->{script_id}{value} =~ m{^scripts/species/humans\.txt#} } @$check;
my ($sq) = grep { $_->{squad_id} && $_->{squad_id}{value} == $squadId && $_->{script_id}{value} =~ m{^scripts/species/squads\.txt#} } @$check;
die "check failed: men\n" unless @men == $n;
die "check failed: squad\n" unless $sq && $sq->{script_id}{value} eq "scripts/species/squads.txt#$proto" && $sq->{level}{value} == $f{level}
    && $sq->{team}{value} eq $f{team} && $sq->{reserve}{value} eq $f{reserve} && $sq->{group_name}{value} eq $f{group_name};
if ($dry) { print "DRY RUN - nothing was written\n"; exit 0 }
my $tmp = "$file.wto_tmp";
open(my $oh, '>:raw', $tmp) or die "$tmp: $!\n";
print $oh $out;
close $oh or die "$tmp: $!\n";
rename($tmp, $file) or die "cannot replace $file: $!\n";
print "written: " . ($n + 1) . " record(s), " . scalar(@$check) . " in the file\n";
