#!/usr/bin/perl
# Sets the pool of units placed on a map (.spawn): where a unit goes after the mission. Units are chosen by the value
# of a text field.
#
#   perl spawn_set_pool.pl [-n] [-a] <file.spawn> <field>=<value> <pool>
#     -n        show what would change, write nothing
#     -a        a squad or a vehicle without the field reserve gets it (W0, "Dead Man", 2026-11-29: three trucks of
#               the player had none); without -a such records are skipped. The field is added at the end of the record.
#     field     a text field of the record: name (name on the map), group_name, crew, team...
#     pool      garrison - the unit stays with the player (garrison of the next operations);
#               reserve  - the unit goes to the reserve: it is offered in the shop of the next operation and is lost
#                          at the next refresh of the reserve if it is not bought;
#               false    - not in the pool (most units of the vanilla maps); none is also met on vanilla maps
#
# Example (map «Клад»: the sappers are offered in the shop of «Змея» instead of staying in the garrison):
#   perl spawn_set_pool.pl D:\Games\Warfare\basis\spawns\mission_camp.spawn group_name=enginers reserve
#
# The field is "reserve" of the record of a squad or a vehicle (the men of a squad have no such field); a trigger sets the
# same thing with the 6th parameter of a_spawnGroupToZone / a_spawnUnitToZone (memo, section 11). How the pools behave
# was checked on the saves of the user (2026-11-17, docs\Warfare_Modding_Memo.md). The value is a string, so the file
# changes its length: the format has no table of offsets (spawn_squad_proto.pl). The file is checked by parsing it again.
use strict; use warnings;

my ($dry, $add) = (0, 0);
while (@ARGV && $ARGV[0] =~ /^-[na]$/) { my $o = shift @ARGV; if ($o eq '-n') { $dry = 1 } else { $add = 1 } }
die "usage: perl spawn_set_pool.pl [-n] [-a] <file.spawn> <field>=<value> <garrison|reserve|false|none>\n" unless @ARGV == 3;
my ($file, $sel, $pool) = @ARGV;
my ($field, $value) = $sel =~ /^([A-Za-z_]+)=(.*)$/ or die "selector must be <field>=<value>\n";
die "pool must be garrison, reserve, false or none\n" unless $pool =~ /^(garrison|reserve|false|none)$/;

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
            $p = $fieldsub->($p, undef) for 1 .. $k;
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
        $p = $fieldsub->($p, \%fields) for 1 .. $k;
        $fields{_rec} = { start => $start, end => $p, n => $k };   # where the record is, for -a
        push @recs, \%fields;
    }
    die "parsed past the end of the file\n" if $p != length $d;
    die "header says $count records, the file has " . scalar(@recs) . "\n" if $count != @recs;
    return \@recs;
}

my $recs = parse($data);
my @hit = grep { $_->{$field} && $_->{$field}{type} == 2 && $_->{$field}{value} eq $value } @$recs;
die "no record with $field=$value\n" unless @hit;
my @edits;   # { at, len, text }: replace len bytes at offset at
for my $r (@hit) {
    my ($sid) = ($r->{script_id} ? $r->{script_id}{value} : '?') =~ /([^#\/]+)$/;
    unless ($r->{reserve} && $r->{reserve}{type} == 2) {
        my $unit = ($r->{script_id} ? $r->{script_id}{value} : '') =~ m{species/(squads|cars|tanks|helicopters|airplanes)\.txt#};
        if ($add && $unit) {
            print "  $sid: no field reserve, added: $pool\n";
            push @edits, { at => $r->{_rec}{start} + 8, len => 4, text => pack('V', $r->{_rec}{n} + 1) },
                         { at => $r->{_rec}{end}, len => 0, text => "reserve\0" . pack('V', 2) . "$pool\0" };
        } else { print "  $sid: no field reserve, skipped\n" }
        next;
    }
    my $old = $r->{reserve}{value};
    print "  $sid: reserve $old -> $pool\n";
    push @edits, { at => $r->{reserve}{at}, len => $r->{reserve}{len}, text => $pool } if $old ne $pool;
}
if (!@edits) { print "nothing to change\n"; exit 0 }
my $out = $data;
# from the end of the file, so that the offsets of the earlier edits stay valid
substr($out, $_->{at}, $_->{len}) = $_->{text} for sort { $b->{at} <=> $a->{at} } @edits;
my $check = parse($out);
die "check failed: number of records changed\n" if @$check != @$recs;
my @after = grep { $_->{$field} && $_->{$field}{type} == 2 && $_->{$field}{value} eq $value } @$check;
die "check failed: the records were not changed\n" if grep { $_->{reserve} && $_->{reserve}{value} ne $pool } @after;
if ($dry) { print "DRY RUN - nothing was written\n"; exit 0 }
my $tmp = "$file.wto_tmp";
open(my $oh, '>:raw', $tmp) or die "$tmp: $!\n";
print $oh $out;
close $oh or die "$tmp: $!\n";
rename($tmp, $file) or die "cannot replace $file: $!\n";
print "written: " . scalar(@edits) . " record(s)\n";
