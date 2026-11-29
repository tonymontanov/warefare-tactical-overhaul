#!/usr/bin/perl
# Gives a name to a building of a map (.spawn), so that triggers can send squads into it (a_moveUnitToBuilding,
# a_enterBuildingUnit, a_enterBuildingGroup look a building up by its name).
#
#   perl spawn_name_building.pl [-n] <file.spawn> <type> <x> <y> <name>
#     -n     show what would change, write nothing
#     type   the part of script_id after '#': ar_chenini_house_04, ar_cafe_02 ...
#     x y    the position of the building (as the map editor shows it, or a dump of the map); exactly one building
#            of this type must stand within 1 m of the point
#     name   letters, digits, _ ; no other record of the map may have it
#
# The record is found by the end of its script_id, so the tool names units placed by the map editor without a name as
# well (cars.txt#car_grad, squads.txt#ar_mortar_team_01: "Magic Lamp", 2026-11-30, for a_attackZone).
#
# Example ("Dead Man", 2026-11-27: houses north of the lake of the oasis for the enemy posts of the village):
#   perl spawn_name_building.pl D:\Games\Warfare\basis\spawns\mission_airport.spawn ar_chenini_house_04 728.8 156.6 wto_house_n1
#
# A building placed on a map has no field "name" until the map editor names it; the editor then also writes its
# property fields (burnable, main_building, prop_combo...). The tool adds the field name only, the way the vanilla
# record of the pole atack1 of mission_airport has it (com_pole_02: the base fields and name). A building that
# already has a name gets the new one. Records: memo, section 11 (u32 0, "DTA\0", u32 number of fields, fields); the
# field is added at the end of the record and the number of its fields grows; the format has no table of offsets.
# The file is checked by parsing it again. Edit a map only while the game and the map editor are closed.
use strict; use warnings;

my $dry = 0;
if (@ARGV && $ARGV[0] eq '-n') { $dry = 1; shift @ARGV }
die "usage: perl spawn_name_building.pl [-n] <file.spawn> <type> <x> <y> <name>\n" unless @ARGV == 5;
my ($file, $type, $x, $y, $name) = @ARGV;
die "bad name: $name (letters, digits, _)\n" unless $name =~ /^[A-Za-z0-9_]+$/;
for ($x, $y) { die "bad number: $_\n" unless /^-?\d+(\.\d+)?$/ }

open(my $fh, '<:raw', $file) or die "$file: $!\n";
my $data = do { local $/; <$fh> };
close $fh;

# records: { f => { field => { type, value, at, len } }, start, end, nfields }; fields of a structure as a.b
sub parse {
    my ($d) = @_;
    my $count = unpack('V', substr($d, 4, 4));
    my $p = 8;
    my @recs;
    my $fieldsub;
    $fieldsub = sub {
        my ($p, $fields, $prefix) = @_;
        my $e = index($d, "\0", $p);
        die "broken field at $p\n" if $e < 0;
        my $fname = $prefix . substr($d, $p, $e - $p);
        $p = $e + 1;
        my $t = unpack('V', substr($d, $p, 4));
        $p += 4;
        if ($t == 0 || $t == 1) {
            $fields->{$fname} = { type => $t, value => unpack($t ? 'f<' : 'V', substr($d, $p, 4)) };
            $p += 4;
        } elsif ($t == 2) {
            my $z = index($d, "\0", $p);
            die "broken string at $p\n" if $z < 0;
            $fields->{$fname} = { type => 2, value => substr($d, $p, $z - $p), at => $p, len => $z - $p };
            $p = $z + 1;
        } elsif ($t == 4) {
            my $k = unpack('V', substr($d, $p, 4));
            $p += 4;
            $p = $fieldsub->($p, $fields, "$fname.") for 1 .. $k;
        } else { die "unknown field type $t at $p\n" }
        return $p;
    };
    while ($p < length $d) {
        die "no record at $p\n" unless substr($d, $p, 8) eq "\0\0\0\0DTA\0";
        my $start = $p;
        $p += 8;
        my $k = unpack('V', substr($d, $p, 4));
        $p += 4;
        my %fields;
        $p = $fieldsub->($p, \%fields, '') for 1 .. $k;
        push @recs, { f => \%fields, start => $start, end => $p, nfields => $k };
    }
    die "parsed past the end of the file\n" if $p != length $d;
    die "header says $count records, the file has " . scalar(@recs) . "\n" if $count != @recs;
    return \@recs;
}

sub text { my ($r, $f) = @_; my $v = $r->{f}{$f}; return $v && $v->{type} == 2 ? $v->{value} : undef }
sub near {
    my ($r) = @_;
    return 0 unless (text($r, 'script_id') // '') =~ /#\Q$type\E$/;
    my ($px, $py) = map { $r->{f}{$_} ? $r->{f}{$_}{value} : undef } 'position.x', 'position.y';
    return defined $px && defined $py && ($px - $x) ** 2 + ($py - $y) ** 2 <= 1;
}

my $recs = parse($data);
my @hit = grep { near($_) } @$recs;
die "no $type within 1 m of $x,$y\n" unless @hit;
die scalar(@hit) . " records of $type within 1 m of $x,$y, give a point closer to one of them\n" if @hit > 1;
my $rec = $hit[0];
for my $r (@$recs) {
    next if $r == $rec;
    die "the name $name is taken (" . (text($r, 'script_id') // '?') . ")\n" if (text($r, 'name') // '') eq $name;
}
my $old = text($rec, 'name');
printf "  %s at %.1f %.1f: name %s -> %s\n", $type, $rec->{f}{'position.x'}{value}, $rec->{f}{'position.y'}{value},
    defined $old ? "'$old'" : '(none)', $name;

if (defined $old) {
    my $v = $rec->{f}{name};
    substr($data, $v->{at}, $v->{len}) = $name;
} else {
    substr($data, $rec->{start} + 8, 4) = pack('V', $rec->{nfields} + 1);
    substr($data, $rec->{end}, 0) = "name\0" . pack('V', 2) . "$name\0";
}

# check: the file parses, the building has the name, the number of records is the same
my $again = parse($data);
die "number of records changed\n" if @$again != @$recs;
my @named = grep { (text($_, 'name') // '') eq $name } @$again;
die "check failed: " . scalar(@named) . " records named $name\n" unless @named == 1 && near($named[0]);

if ($dry) { print "DRY RUN - nothing was written\n"; exit 0 }
open($fh, '>:raw', $file) or die "$file: $!\n";
print $fh $data;
close $fh;
print "written: $file\n";
