#!/usr/bin/perl
# Gives a squad placed on a map (.spawn) another prototype, keeping everything else (position, level of experience,
# name, group, team...).
#
#   perl spawn_squad_proto.pl [-n] <file.spawn> <squad name on the map> <prototype>
#   perl spawn_squad_proto.pl [-n] <file.spawn> group=<group name of the squad> <prototype>
#   perl spawn_squad_proto.pl [-n] <file.spawn> groups=<group name> <prototype>
#   perl spawn_squad_proto.pl [-n] <file.spawn> proto=<prototype the squads have now> <prototype>
#     -n   show what would change, write nothing
#     -x   a squad may have more men on the map than the base row (a squad of the map editor, e.g. the 7 rangers of
#          mission11a): the extra men get the men of the base row in turn, from the first one; the engine keeps all
#          the men of the map. Without -x such a squad is an error. Fewer men than the base is always an error.
#     group=...  for a squad without a name (it must be the only squad of the group)
#     groups=...  all squads in one group, including unnamed squads (check with -n first)
#     proto=...  every squad of the map with this prototype, e.g. proto=us_infantry_01 (the plain marines)
#
# Example (squad "us_pmc_team_01" of the map gets C-4, a sniper with M16 LCU and a machine gunner with M240 in places
# 3 and 4 of the 4-man base us_pmc_team_01):
#   perl spawn_squad_proto.pl D:\Games\Warfare\basis\spawns\intro.spawn us_pmc_team_01 us_pmc_team_01__v95__c240__b1__ginf_c4__m3__twto_pmc_m16lcu__m4__twto_pmc_m240
# The squad on the map must have as many men as the base row, and m<i> must be a place of the base: wto.dll builds the
# squad from the base and only replaces men, it never adds them (a pair m5 on a 4-man base is ignored in the game).
#
# Why: a squad placed in the map editor stores its men one by one (records humans.txt#<man> linked by squad_id), so the
# composition is fixed on the map; default states of the upgrade panel (WTO.DEFAULTS) touch only the reserve of a shop.
# The prototype may be a name of the upgrade panel, <base>__<tag>__... (R6 section 4.11): the squad record gets this name
# (it goes into the pool with it after the mission), and man number i gets the human of the tag pair m<i>__t<human>, the
# others the men of the base row of squads.xml; the tags of the men (all but m/t, c<N>, b<N>, e.g. __v95__ginf_c4 of C-4)
# are added to the name of every man, as wto.dll does it, because the engine takes the men of a map from the map.
# The prototype must be a row of squads.xml, and the men with tags rows of humans.xml: the map editor does not know other
# names, and the engine replaces a squad whose name is not in that table (docs\Warfare_Modding_Memo.md, section 11).
#
# Format of .spawn (checked on every map of the mod): u32 version, u32 number of records, then records, each
# "u32 0, DTA\0, u32 number of fields, fields"; a field is name\0, u32 type (0 int, 1 float, 2 string\0, 4 struct:
# u32 count + fields) and the value. There is no table of offsets, so strings may change their length.
use strict; use warnings;

my ($dry, $extra) = (0, 0);
while (@ARGV && $ARGV[0] =~ /^-[nx]$/) { my $o = shift @ARGV; $dry = 1 if $o eq '-n'; $extra = 1 if $o eq '-x' }
die "usage: perl spawn_squad_proto.pl [-n] [-x] <file.spawn> <squad name on the map | group=<group> | groups=<group> | proto=<prototype>> <prototype>\n" unless @ARGV == 3;
my ($file, $squadName, $proto) = @ARGV;
die "bad prototype name: $proto\n" unless $proto =~ /^[A-Za-z0-9_]+$/;

# ---- squads.xml: members of the base row, and is the prototype a row?
(my $here = $0) =~ s/[^\\\/]+$//;
my $squads = "${here}../../basis/scripts/species/squads.xml";
open(my $sx, '<:raw', $squads) or die "$squads: $!\n";
my %rows;
{ local $/ = '</Row>';
  while (my $row = <$sx>) {
      my @cells = $row =~ /<Data[^>]*>([^<]*)</g;
      next unless @cells;
      # columns 2..13 are member1..member12; empty cells are skipped in the file, members stop at the first non-human
      $rows{$cells[0]} = [ @cells ];
  } }
close $sx;
(my $base = $proto) =~ s/__.*//;
die "base squad $base is not in squads.xml\n" unless $rows{$base};
warn "WARNING: $proto is not a row of squads.xml: the map editor will not know it\n" unless $rows{$proto};
# members: the cells after the sysname that are rows of humans.xml (empty member cells are not written in the file)
my $humans = "${here}../../basis/scripts/species/humans.xml";
open(my $hx, '<:raw', $humans) or die "$humans: $!\n";
my %human;
{ local $/ = '</Row>';
  while (my $row = <$hx>) { my ($n) = $row =~ /<Data[^>]*>([^<]*)</; $human{$n} = 1 if defined $n } }
close $hx;
# a member written as "a:b" (us_delta_01_engineer: us_delta_01_m16:us_delta_01_hk41) is the man "a" in the engine
# (R6 section 4.18); W0, 2026-11-26
my @members = grep { defined $_ && $human{$_} } map { my $m = $_; $m =~ s/:.*// if defined $m; $m } @{ $rows{$base} }[1 .. 12];
die "no members found for $base\n" unless @members;
my @baseMen = @members;    # for the extra men of -x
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
# tags passed on to every man, as wto.dll does it (dyn.inc, dyn_make_squad): all tags except the pairs m<i> t<human>,
# the price c<N> and the specialty b0..b2; a man of the map must have the name the squad description gives him
my $pass = '';
for (my $i = 0; $i < @tags; $i++) {
    if ($tags[$i] =~ /^m/ && $i + 1 < @tags && $tags[$i + 1] =~ /^t/) { $i++; next }
    next if $tags[$i] =~ /^c/ || $tags[$i] =~ /^b[0-2]$/;
    $pass .= "__$tags[$i]";
}
if ($pass ne '') {
    $_ .= $pass for @members, @baseMen;
    for (@members) { warn "WARNING: $_ is not a row of humans.xml: the game builds it (wto.dll), the map editor will not know it\n" unless $human{$_} }
}

# ---- .spawn
open(my $fh, '<:raw', $file) or die "$file: $!\n";
my $data = do { local $/; <$fh> };
close $fh;

sub parse {
    my ($d) = @_;
    my ($ver, $count) = unpack('VV', substr($d, 0, 8));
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
            my $z = index($d, "\0", $p);
            die "broken string at $p\n" if $z < 0;
            $fields->{$name} = { type => 2, value => substr($d, $p, $z - $p), at => $p, len => $z - $p } if $fields;
            $p = $z + 1;
        } elsif ($t == 4) {
            my $k = unpack('V', substr($d, $p, 4));
            $p += 4;
            $p = $field->($p, undef) for 1 .. $k;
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
    return ($ver, $count, \@recs);
}

my ($ver, $count, $recs) = parse($data);
my $sid = sub { my ($r) = @_; $r->{script_id} ? $r->{script_id}{value} : '' };
# the squad by its name on the map; "group=<group_name>" - by its group (W3, 2026-11-25: the rangers of the Black Hawks
# of mission3a have no name, only the groups heli_infantry_01/02); "proto=<prototype>" - every squad of the map that has
# this prototype now (W3, 2026-11-25: the plain marines and rangers of the maps get the default composition)
my ($byField, $key, $all) = $squadName =~ /^group=(.+)$/ ? ('group_name', $1, 0)
                          : $squadName =~ /^groups=(.+)$/ ? ('group_name', $1, 1)
                          : $squadName =~ /^proto=(.+)$/ ? ('script_id', "scripts/species/squads.txt#$1", 1)
                          : ('name', $squadName, 0);
my @squad = grep { $sid->($_) =~ m{^scripts/species/squads\.txt#} && $_->{$byField} && $_->{$byField}{value} eq $key } @$recs;
die "no squad with $byField '$key' on the map\n" unless @squad;
die scalar(@squad) . " squads with $byField '$key' on the map\n" if @squad > 1 && !$all;

my @edits;    # [offset, length, new text, label]
my $newSquad = "scripts/species/squads.txt#$proto";
for my $sq (@squad) {
    my $id = $sq->{squad_id}{value};
    my $str = sub { my ($f) = @_; ($sq->{$f} && defined $sq->{$f}{value}) ? $sq->{$f}{value} : '' };
    my $label = $str->('name') ne '' ? $str->('name') : $str->('group_name') ne '' ? 'group ' . $str->('group_name') : "squad_id $id";
    my @men = grep { $sid->($_) =~ m{^scripts/species/humans\.txt#} && $_->{squad_id} && $_->{squad_id}{value} == $id } @$recs;
    die "squad '$label' has " . scalar(@men) . " men on the map, $base has " . scalar(@members) . "\n"
        if @men < @members || (@men > @members && !$extra);
    my @mine;
    push @mine, [ $sq->{script_id}{at}, $sq->{script_id}{len}, $newSquad, 'squad' ] if $sq->{script_id}{value} ne $newSquad;
    for my $i (0 .. $#men) {
        # -x: a man beyond the base gets the men of the base row in turn, from the first one
        my $new = "scripts/species/humans.txt#" . ($i < @members ? $members[$i] : $baseMen[($i - @members) % @baseMen]);
        push @mine, [ $men[$i]{script_id}{at}, $men[$i]{script_id}{len}, $new, 'man ' . ($i + 1) ] if $men[$i]{script_id}{value} ne $new;
    }
    printf "%s: squad '%s', team %s, level %s, %d men\n", $file, $label, ($str->('team') || '?'),
        ($sq->{level} ? $sq->{level}{value} : '?'), scalar(@men);
    for my $e (sort { $a->[0] <=> $b->[0] } @mine) {
        printf "  %-6s %s -> %s\n", $e->[3], substr($data, $e->[0], $e->[1]), $e->[2];
    }
    print "  nothing to change\n" unless @mine;
    push @edits, @mine;
}
if (!@edits) { exit 0 }

my $out = $data;
substr($out, $_->[0], $_->[1]) = $_->[2] for sort { $b->[0] <=> $a->[0] } @edits;

# the result must parse the same way, with only these strings changed
my (undef, $count2, $recs2) = parse($out);
die "check failed: number of records changed\n" if $count2 != $count;
for my $i (0 .. $#$recs) {
    my ($a, $b) = ($recs->[$i], $recs2->[$i]);
    die "check failed: record $i has other fields\n" if join(',', sort keys %$a) ne join(',', sort keys %$b);
    for my $k (keys %$a) {
        next if $k eq 'script_id';
        die "check failed: record $i, field $k changed\n" if $a->{$k}{value} ne $b->{$k}{value};
    }
}

if ($dry) { print "DRY RUN - nothing was written\n"; exit 0 }
my $tmp = "$file.wto_tmp";
open(my $oh, '>:raw', $tmp) or die "$tmp: $!\n";
print $oh $out;
close $oh or die "$tmp: $!\n";
rename($tmp, $file) or die "cannot replace $file: $!\n";
printf "written: %d bytes (was %d)\n", length $out, length $data;
