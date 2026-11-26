#!/usr/bin/perl
# Adds a trigger zone to a map (.spawn): a copy of a zone of the map with a new name, centre and size.
#
#   perl spawn_add_zone.pl [-n] <file.spawn> <zone to copy> <new name> <x> <y> [<size x> <size y>]
#     -n            show what would be added, write nothing
#     zone to copy  name of a zone of the map; the copy keeps its shape, side, type (passive...), state (active),
#                   radii, height (position.z) and orientation
#     x y           centre of the new zone
#     size x/y      of a rectangle, metres (default: as the copied zone)
#
# Example (missionN2: a 4 x 4 m zone in the northern half of the crossroads p11, the stop of a BMP of the blockade):
#   perl spawn_add_zone.pl D:\Games\Warfare\basis\spawns\missionN2.spawn p11 block_01_n 805.3 382.7 4 4
#
# Why: a trigger can send a unit only to a zone (a_moveUnitToZone) - there is no order "to a point" and no order to
# turn a unit (locale\trigger_actions.xml) - so a small zone is the precise target. The map editor makes zones too,
# but the agent does not drive the editor.
#
# Records: a zone is one record scripts/species/trigger_zones.txt#Rectangle (or #Circle) with the fields script_id,
# position, trailer_link_id, orientation, squad_id, team, tractor_link_id, name, active, call_radius, detect_radius,
# evalution_factor, refresh_period, type, size; their order differs from zone to zone (as the editor wrote them) and the
# copy keeps the order of the copied zone. The size of a vanilla zone is a struct size {x, y}, the size of a zone made
# by the map editor of the mod is two flat floats size.x, size.y (zoneheli1 of missionN2): both are understood. Zones have no entity_id, and zones of one map share trailer_link_id and
# squad_id (missionN2: p1..p15, e6n, m5n2 - 3759318074 and 720285366), so the copy keeps them as well. The record is
# added at the end and the number of records in the header grows; the format has no table of offsets
# (spawn_squad_proto.pl). The file is checked by parsing it again.
use strict; use warnings;

my $dry = 0;
if (@ARGV && $ARGV[0] eq '-n') { $dry = 1; shift @ARGV }
die "usage: perl spawn_add_zone.pl [-n] <file.spawn> <zone to copy> <new name> <x> <y> [<size x> <size y>]\n"
    unless @ARGV == 5 || @ARGV == 7;
my ($file, $from, $name, $x, $y, $sx, $sy) = @ARGV;
die "bad zone name: $name (letters, digits, _)\n" unless $name =~ /^[A-Za-z0-9_]+$/;
for (grep { defined } $x, $y, $sx, $sy) { die "bad number: $_\n" unless /^-?\d+(\.\d+)?$/ }
die "size must be positive\n" if defined $sx && ($sx <= 0 || $sy <= 0);

open(my $fh, '<:raw', $file) or die "$file: $!\n";
my $data = do { local $/; <$fh> };
close $fh;

# ---- parse: every record as a list of fields { name, type, value } (a struct: value = list of fields)
sub parse {
    my ($d) = @_;
    my $count = unpack('V', substr($d, 4, 4));
    my $p = 8;
    my @recs;
    my $field;
    $field = sub {
        my ($p) = @_;
        my $e = index($d, "\0", $p);
        die "broken field at $p\n" if $e < 0;
        my $n = substr($d, $p, $e - $p);
        $p = $e + 1;
        my $t = unpack('V', substr($d, $p, 4));
        $p += 4;
        my $v;
        if ($t == 0 || $t == 1) {
            $v = unpack($t ? 'f<' : 'V', substr($d, $p, 4));
            $p += 4;
        } elsif ($t == 2) {
            my $z = index($d, "\0", $p);
            die "broken string at $p\n" if $z < 0;
            $v = substr($d, $p, $z - $p);
            $p = $z + 1;
        } elsif ($t == 4) {
            my $k = unpack('V', substr($d, $p, 4));
            $p += 4;
            $v = [];
            for (1 .. $k) { my $f; ($p, $f) = $field->($p); push @$v, $f }
        } else { die "unknown field type $t at $p\n" }
        return ($p, { name => $n, type => $t, value => $v });
    };
    while ($p < length $d) {
        die "no record at $p\n" unless substr($d, $p, 8) eq "\0\0\0\0DTA\0";
        $p += 8;
        my $k = unpack('V', substr($d, $p, 4));
        $p += 4;
        my @fields;
        for (1 .. $k) { my $f; ($p, $f) = $field->($p); push @fields, $f }
        push @recs, \@fields;
    }
    die "parsed past the end of the file\n" if $p != length $d;
    die "header says $count records, the file has " . scalar(@recs) . "\n" if $count != @recs;
    return \@recs;
}
sub get { my ($fields, $n) = @_; for (@$fields) { return $_ if $_->{name} eq $n } return undef }
sub text { my ($fields, $n) = @_; my $f = get($fields, $n); return ($f && $f->{type} == 2) ? $f->{value} : undef }
sub ser {
    my ($f) = @_;
    my $s = "$f->{name}\0" . pack('V', $f->{type});
    if ($f->{type} == 0) { $s .= pack('V', $f->{value}) }
    elsif ($f->{type} == 1) { $s .= pack('f<', $f->{value}) }
    elsif ($f->{type} == 2) { $s .= "$f->{value}\0" }
    else { $s .= pack('V', scalar @{ $f->{value} }) . join('', map { ser($_) } @{ $f->{value} }) }
    return $s;
}
sub copyf { my ($f) = @_; return { %$f, value => ref $f->{value} ? [ map { copyf($_) } @{ $f->{value} } ] : $f->{value} } }

my $recs = parse($data);
my @zones = grep { (text($_, 'script_id') // '') =~ m{^scripts/species/trigger_zones\.txt#} } @$recs;
my @tpl = grep { (text($_, 'name') // '') eq $from } @zones;
die "no zone $from on the map\n" unless @tpl;
die "the map has " . scalar(@tpl) . " zones named $from\n" if @tpl > 1;
die "name $name is already used on the map\n" if grep { (text($_, 'name') // '') eq $name } @$recs;

my $new = [ map { copyf($_) } @{ $tpl[0] } ];
get($new, 'name')->{value} = $name;
# a vector field: the struct <n> {x, y, z} of the vanilla maps, or the flat floats <n>.x, <n>.y of zones made by the
# map editor of the mod (zoneheli1 of missionN2 has a struct position and a flat size.x, size.y)
sub vec_ {
    my ($fields, $n, $c) = @_;
    my $s = get($fields, $n);
    return get($s->{value}, $c) if $s && $s->{type} == 4;
    return get($fields, "$n.$c");
}
my ($px, $py, $pz) = map { vec_($new, 'position', $_) } qw(x y z);
die "zone $from has no position\n" unless $px && $py && $pz;
$px->{value} = $x;
$py->{value} = $y;
my ($zx, $zy) = map { vec_($new, 'size', $_) } qw(x y);
if (defined $sx) {
    die "zone $from has no size (a circle?): give no size\n" unless $zx && $zy;
    $zx->{value} = $sx;
    $zy->{value} = $sy;
}
my $shape = text($new, 'script_id'); $shape =~ s/.*#//;
printf "  zone %s (%s, copy of %s): centre %.2f %.2f %.2f%s, team %s, %s, %s\n", $name, $shape, $from, $x, $y, $pz->{value},
    ($zx ? sprintf(', size %.2f x %.2f', $zx->{value}, $zy->{value}) : ''),
    text($new, 'team') // '?', text($new, 'type') // '?', text($new, 'active') // '?';

my $out = $data . pack('V', 0) . "DTA\0" . pack('V', scalar @$new) . join('', map { ser($_) } @$new);
substr($out, 4, 4) = pack('V', @$recs + 1);
my $check = parse($out);
die "check failed: number of records\n" if @$check != @$recs + 1;
my @got = grep { (text($_, 'name') // '') eq $name } @$check;
die "check failed: the new zone\n" unless @got == 1 && text($got[0], 'script_id') eq text($tpl[0], 'script_id');
if ($dry) { print "DRY RUN - nothing was written\n"; exit 0 }
my $tmp = "$file.wto_tmp";
open(my $oh, '>:raw', $tmp) or die "$tmp: $!\n";
print $oh $out;
close $oh or die "$tmp: $!\n";
rename($tmp, $file) or die "cannot replace $file: $!\n";
print "written: 1 record, " . scalar(@$check) . " in the file\n";
