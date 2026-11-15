#!/usr/bin/perl
# Sets the level of experience of units placed on a map (.spawn), chosen by the value of a text field.
#
#   perl spawn_set_level.pl [-n] <file.spawn> <field>=<value> <level>
#     -n        show what would change, write nothing
#     field     a text field of the record: name (name on the map), crew (crew of a vehicle), group_name, team...
#     level     0 - not set (the unit starts as a recruit); 1..6 - Новобранец, Способный, Опытный, Эксперт, Ветеран, Элита
#
# Examples (map «Нить судьбы»):
#   perl spawn_set_level.pl D:\Games\Warfare\basis\spawns\intro.spawn name=us_pmc_team_01 4
#   perl spawn_set_level.pl D:\Games\Warfare\basis\spawns\intro.spawn crew=us_pmc_escort_01 4
#
# How the engine reads it (logic.dll FUN_100ee9c0 -> FUN_100ec9e0): level 0 changes nothing; level N gives the unit the
# experience of threshold N-1 of its profile (exp_levels.xml, section #levels; N above the number of thresholds is cut to
# the last one). The game counts the levels from «Способный» (1) to «Элита» (5), so its «3rd level», «Эксперт», is 4 here.
# The field is an integer, it is changed in place; the file is checked by parsing it again (format: spawn_squad_proto.pl).
use strict; use warnings;

my $dry = 0;
if (@ARGV && $ARGV[0] eq '-n') { $dry = 1; shift @ARGV }
die "usage: perl spawn_set_level.pl [-n] <file.spawn> <field>=<value> <level 0..6>\n" unless @ARGV == 3;
my ($file, $sel, $level) = @ARGV;
my ($field, $value) = $sel =~ /^([A-Za-z_]+)=(.*)$/ or die "selector must be <field>=<value>\n";
die "level must be 0..6\n" unless $level =~ /^[0-6]$/;
my @names = qw(не_задан Новобранец Способный Опытный Эксперт Ветеран Элита);

open(my $fh, '<:raw', $file) or die "$file: $!\n";
my $data = do { local $/; <$fh> };
close $fh;

sub parse {
    my ($d) = @_;
    my $count = unpack('V', substr($d, 4, 4));
    my $p = 8;
    my @recs;
    my $fieldsub;
    $fieldsub = sub {
        my ($p, $fields) = @_;
        my $e = index($d, "\0", $p);
        die "broken field at $p\n" if $e < 0;
        my $name = substr($d, $p, $e - $p);
        $p = $e + 1;
        my $t = unpack('V', substr($d, $p, 4));
        $p += 4;
        if ($t == 0 || $t == 1) {
            $fields->{$name} = { type => $t, value => unpack($t ? 'f<' : 'V', substr($d, $p, 4)), at => $p } if $fields;
            $p += 4;
        } elsif ($t == 2) {
            my $z = index($d, "\0", $p);
            die "broken string at $p\n" if $z < 0;
            $fields->{$name} = { type => 2, value => substr($d, $p, $z - $p) } if $fields;
            $p = $z + 1;
        } elsif ($t == 4) {
            my $k = unpack('V', substr($d, $p, 4));
            $p += 4;
            $p = $fieldsub->($p, undef) for 1 .. $k;
        } else { die "unknown field type $t at $p\n" }
        return $p;
    };
    while ($p < length $d) {
        die "no record at $p\n" unless substr($d, $p, 8) eq "\0\0\0\0DTA\0";
        $p += 8;
        my $k = unpack('V', substr($d, $p, 4));
        $p += 4;
        my %fields;
        $p = $fieldsub->($p, \%fields) for 1 .. $k;
        push @recs, \%fields;
    }
    die "parsed past the end of the file\n" if $p != length $d;
    die "header says $count records, the file has " . scalar(@recs) . "\n" if $count != @recs;
    return \@recs;
}

my $recs = parse($data);
my @hit = grep { $_->{$field} && $_->{$field}{type} == 2 && $_->{$field}{value} eq $value } @$recs;
die "no record with $field=$value\n" unless @hit;
my $out = $data;
my $changed = 0;
for my $r (@hit) {
    my ($sid) = ($r->{script_id} ? $r->{script_id}{value} : '?') =~ /([^#\/]+)$/;
    die "record $sid with $field=$value has no integer field level\n" unless $r->{level} && $r->{level}{type} == 0;
    my $old = $r->{level}{value};
    printf "  %s: level %d (%s) -> %d (%s)\n", $sid, $old, $names[$old] // '?', $level, $names[$level];
    next if $old == $level;
    substr($out, $r->{level}{at}, 4) = pack('V', $level);
    $changed++;
}
if (!$changed) { print "nothing to change\n"; exit 0 }
my $check = parse($out);
die "check failed: number of records changed\n" if @$check != @$recs;
if ($dry) { print "DRY RUN - nothing was written\n"; exit 0 }
my $tmp = "$file.wto_tmp";
open(my $oh, '>:raw', $tmp) or die "$tmp: $!\n";
print $oh $out;
close $oh or die "$tmp: $!\n";
rename($tmp, $file) or die "cannot replace $file: $!\n";
print "written: $changed record(s)\n";
