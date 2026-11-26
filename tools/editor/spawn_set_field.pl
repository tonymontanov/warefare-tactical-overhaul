#!/usr/bin/perl
# Sets text fields of records of a map (.spawn): the group, the name and other text fields of units placed on the map.
#
#   perl spawn_set_field.pl [-n] [-t <type>] <file.spawn> <selector> <field>=<value> [<field>=<value> ...]
#     -n        show what would change, write nothing
#     -t        only the records of this type (the part of script_id after '#': ar_house_glass_wall_01, us_delta_01...)
#     selector  <field>=<value> - the records whose text field has this value (several records may match);
#               @<x>,<y>        - the unit (squad, car, tank, helicopter, airplane) standing within 1 m of the point
#                                 (position x, y of the record, as the map editor shows them); exactly one must match
#     field     a text field the record already has: group_name, name, team, ai_type, behavior_mode, reserve, crew...
#               An empty value is written as <field>= .
#
# Examples (map «Пилигрим», 2026-11-20: a T-72 placed without a group and a name):
#   perl spawn_set_field.pl D:\Games\Warfare\basis\spawns\region1.spawn @613.2,826.0 group_name=Counterattack_02 name=Counterattack_02_t72_01
#   perl spawn_set_field.pl -n D:\Games\Warfare\basis\spawns\region1.spawn group_name=police1 behavior_mode=normal
# A building assembled from parts (missionN2, 2026-11-26: the glass house house_130 - floor, foundation, 4 walls - had its
# name on every part; the squad enters only the floor, the part with entries in its .lbox): the name off the other parts
#   perl spawn_set_field.pl -t ar_house_glass_wall_01 D:\Games\Warfare\basis\spawns\missionN2.spawn name=house_130 name=
#
# A unit is referred to by triggers by its name (a_moveUnitToZone, a_enterUnitToTech...) or by its group
# (a_moveGroupToZone...), so a name must be unique on the map: the tool refuses a name another record already has.
# The pool of a unit (field reserve) has its own tool spawn_set_pool.pl. Format of the file: memo, section 11; the values
# are strings, so the file changes its length (the format has no table of offsets). The file is checked by parsing it again.
use strict; use warnings;

my $dry = 0;
my $type;
while (@ARGV && $ARGV[0] =~ /^-[nt]$/) {
    my $o = shift @ARGV;
    if ($o eq '-n') { $dry = 1 } else { $type = shift @ARGV; die "-t needs a type\n" unless defined $type && $type ne '' }
}
die "usage: perl spawn_set_field.pl [-n] [-t <type>] <file.spawn> <field>=<value>|\@<x>,<y> <field>=<value> [...]\n" unless @ARGV >= 3;
my ($file, $sel, @sets) = @ARGV;
my %set;
for (@sets) {
    my ($f, $v) = /^([A-Za-z_]+)=(.*)$/ or die "a change must be <field>=<value>: $_\n";
    die "field $f is given twice\n" if exists $set{$f};
    die "a value cannot contain a zero byte\n" if $v =~ /\0/;
    $set{$f} = $v;
}

open(my $fh, '<:raw', $file) or die "$file: $!\n";
my $data = do { local $/; <$fh> };
close $fh;

# Records: a list of hashes field => { type, value, at, len } (at/len: the bytes of a string value);
# the fields of a structure are stored as <structure>.<field> (position.x).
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
        my $name = $prefix . substr($d, $p, $e - $p);
        $p = $e + 1;
        my $t = unpack('V', substr($d, $p, 4));
        $p += 4;
        if ($t == 0 || $t == 1) {
            $fields->{$name} = { type => $t, value => unpack($t ? 'f<' : 'V', substr($d, $p, 4)) };
            $p += 4;
        } elsif ($t == 2) {
            my $z = index($d, "\0", $p);
            die "broken string at $p\n" if $z < 0;
            $fields->{$name} = { type => 2, value => substr($d, $p, $z - $p), at => $p, len => $z - $p };
            $p = $z + 1;
        } elsif ($t == 4) {
            my $k = unpack('V', substr($d, $p, 4));
            $p += 4;
            $p = $fieldsub->($p, $fields, "$name.") for 1 .. $k;
        } else { die "unknown field type $t at $p\n" }
        return $p;
    };
    while ($p < length $d) {
        die "no record at $p\n" unless substr($d, $p, 8) eq "\0\0\0\0DTA\0";
        $p += 8;
        my $k = unpack('V', substr($d, $p, 4));
        $p += 4;
        my %fields;
        $p = $fieldsub->($p, \%fields, '') for 1 .. $k;
        push @recs, \%fields;
    }
    die "parsed past the end of the file\n" if $p != length $d;
    die "header says $count records, the file has " . scalar(@recs) . "\n" if $count != @recs;
    return \@recs;
}

sub text { my ($r, $f) = @_; return $r->{$f} && $r->{$f}{type} == 2 ? $r->{$f}{value} : undef }
sub unit_type { my ($r) = @_; my $s = text($r, 'script_id') // ''; return $s =~ m{species/(squads|cars|tanks|helicopters|airplanes)\.txt#(.+)$} ? $2 : undef }

my $recs = parse($data);
my @hit;
if ($sel =~ /^@(-?[\d.]+),(-?[\d.]+)$/) {
    my ($x, $y) = ($1, $2);
    @hit = grep { unit_type($_) && $_->{'position.x'} && (($_->{'position.x'}{value} - $x) ** 2 + ($_->{'position.y'}{value} - $y) ** 2) <= 1 } @$recs;
    die "no unit within 1 m of $x,$y\n" unless @hit;
    die scalar(@hit) . " units within 1 m of $x,$y, give a point closer to one of them\n" if @hit > 1;
} elsif (my ($field, $value) = $sel =~ /^([A-Za-z_]+)=(.*)$/) {
    @hit = grep { defined text($_, $field) && text($_, $field) eq $value } @$recs;
    die "no record with $field=$value\n" unless @hit;
} else { die "selector must be <field>=<value> or \@<x>,<y>\n" }
if (defined $type) {
    @hit = grep { (text($_, 'script_id') // '') =~ /#\Q$type\E$/ } @hit;
    die "no record of type $type matches the selector\n" unless @hit;
}

if (exists $set{name} && $set{name} ne '') {
    die "a name is set to one record only, the selector matches " . scalar(@hit) . "\n" if @hit > 1;
    my @same = grep { $_ != $hit[0] && (text($_, 'name') // '') eq $set{name} } @$recs;
    die "name $set{name} is already used by " . (text($same[0], 'script_id') // '?') . "\n" if @same;
}

my @edits;
for my $r (@hit) {
    my $what = unit_type($r) // ((text($r, 'script_id') // '?') =~ s{^.*/}{}r);
    my $pos = $r->{'position.x'} ? sprintf(' at %.1f,%.1f', $r->{'position.x'}{value}, $r->{'position.y'}{value}) : '';
    for my $f (sort keys %set) {
        die "$what$pos: no text field $f\n" unless defined text($r, $f);
        my $old = text($r, $f);
        print "  $what$pos: $f '$old' -> '$set{$f}'\n";
        push @edits, { at => $r->{$f}{at}, len => $r->{$f}{len}, value => $set{$f} } if $old ne $set{$f};
    }
}
if (!@edits) { print "nothing to change\n"; exit 0 }
my $out = $data;
# from the end of the file, so that the offsets of the earlier strings stay valid
substr($out, $_->{at}, $_->{len}) = $_->{value} for sort { $b->{at} <=> $a->{at} } @edits;

my $check = parse($out);
die "check failed: number of records changed\n" if @$check != @$recs;
for my $i (0 .. $#$recs) {
    my ($a, $b) = ($recs->[$i], $check->[$i]);
    my $mine = grep { $_ == $a } @hit;
    for my $f (keys %$a) {
        my $want = $mine && exists $set{$f} ? $set{$f} : $a->{$f}{value};
        die "check failed: record $i, field $f\n" unless exists $b->{$f} && $b->{$f}{value} eq $want;
    }
    die "check failed: record $i has other fields\n" if keys %$a != keys %$b;
}
if ($dry) { print "DRY RUN - nothing was written\n"; exit 0 }
my $tmp = "$file.wto_tmp";
open(my $oh, '>:raw', $tmp) or die "$tmp: $!\n";
print $oh $out;
close $oh or die "$tmp: $!\n";
rename($tmp, $file) or die "cannot replace $file: $!\n";
print "written: " . scalar(@edits) . " field(s)\n";
