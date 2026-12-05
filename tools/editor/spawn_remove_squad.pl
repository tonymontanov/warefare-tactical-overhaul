#!/usr/bin/perl
# Removes a squad placed on a map (.spawn): the record of the squad and the records of its men.
#
#   perl spawn_remove_squad.pl [-n] <file.spawn> <selector> [<selector> ...]
#     -n        show what would be removed, write nothing
#     selector  @<x>,<y>        - the squad standing within 1 m of the point (position x, y of its record, as the map
#                                 editor or a dump of the map shows them); exactly one squad must match
#               name=<name>     - the squad with this name on the map
#
# Example ("Hot reception", 2026-12-05: the vanilla ATGM team, rangers and sappers of the helicopter group us_heli
# removed, so that both helicopter groups are the same - two CIA squads and the snipers):
#   perl spawn_remove_squad.pl D:\Games\Warfare\basis\spawns\mission3c2.spawn @611.4,611.6 @611.4,605.2 @47.6,569.7
#
# A squad of a map is one record squads.txt#<squad> and one record humans.txt#<man> per man, linked by the field
# squad_id (docs\Warfare_Modding_Memo.md, section 11). Zones and vehicles may share a squad_id with other records, so only
# the men (humans.txt#) with the squad_id of the squad are removed with it. The records go, the number of records in the
# header goes down; the format has no table of offsets. The file is checked by parsing it again: the other records must
# stay the same, field by field. Edit a map only while the game and the map editor are closed. A trigger that refers to
# the squad by name or group no longer finds it.
use strict; use warnings;

my $dry = 0;
if (@ARGV && $ARGV[0] eq '-n') { $dry = 1; shift @ARGV }
die "usage: perl spawn_remove_squad.pl [-n] <file.spawn> \@<x>,<y>|name=<name> [...]\n" unless @ARGV >= 2;
my ($file, @sels) = @ARGV;

open(my $fh, '<:raw', $file) or die "$file: $!\n";
my $data = do { local $/; <$fh> };
close $fh;

# Records: { start, end (offsets of the record in the file), f => { field => value } }; structure fields as <s>.<field>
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
        if ($t == 0) { $fields->{$name} = unpack('l<', substr($d, $p, 4)); $p += 4 }
        elsif ($t == 1) { $fields->{$name} = unpack('f<', substr($d, $p, 4)); $p += 4 }
        elsif ($t == 2) {
            my $z = index($d, "\0", $p);
            die "broken string at $p\n" if $z < 0;
            $fields->{$name} = substr($d, $p, $z - $p);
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
        my $start = $p;
        $p += 8;
        my $k = unpack('V', substr($d, $p, 4));
        $p += 4;
        my %fields;
        $p = $fieldsub->($p, \%fields, '') for 1 .. $k;
        push @recs, { start => $start, end => $p, f => \%fields };
    }
    die "parsed past the end of the file\n" if $p != length $d;
    die "header says $count records, the file has " . scalar(@recs) . "\n" if $count != @recs;
    return \@recs;
}

sub sid { my ($r) = @_; return $r->{f}{script_id} // '' }
sub is_squad { my ($r) = @_; return sid($r) =~ m{species/squads\.txt#} }
sub is_man { my ($r) = @_; return sid($r) =~ m{species/humans\.txt#} }
sub kind { my ($r) = @_; return sid($r) =~ s{^.*#}{}r }

my $recs = parse($data);
my (%drop, @report);
for my $sel (@sels) {
    my @hit;
    if ($sel =~ /^@(-?[\d.]+),(-?[\d.]+)$/) {
        my ($x, $y) = ($1, $2);
        @hit = grep { is_squad($_) && defined $_->{f}{'position.x'}
            && (($_->{f}{'position.x'} - $x) ** 2 + ($_->{f}{'position.y'} - $y) ** 2) <= 1 } @$recs;
    } elsif ($sel =~ /^name=(.+)$/) {
        my $n = $1;
        @hit = grep { is_squad($_) && ($_->{f}{name} // '') eq $n } @$recs;
    } else { die "selector must be \@<x>,<y> or name=<name>: $sel\n" }
    die "$sel: no squad\n" unless @hit;
    die "$sel: " . scalar(@hit) . " squads, give a point closer to one of them\n" if @hit > 1;
    my $sq = $hit[0];
    my $id = $sq->{f}{squad_id};
    die "$sel: the squad has no squad_id\n" unless defined $id;
    my @men = grep { is_man($_) && defined $_->{f}{squad_id} && $_->{f}{squad_id} == $id } @$recs;
    die "$sel: no men with squad_id $id\n" unless @men;
    my @others = grep { $_ != $sq && is_squad($_) && defined $_->{f}{squad_id} && $_->{f}{squad_id} == $id } @$recs;
    die "$sel: another squad (" . kind($others[0]) . ") has the same squad_id $id\n" if @others;
    $drop{$_->{start}} = $_ for $sq, @men;
    push @report, sprintf("  %s at %.1f,%.1f (group '%s', name '%s'): squad + %d men (%s)", kind($sq), $sq->{f}{'position.x'},
        $sq->{f}{'position.y'}, $sq->{f}{group_name} // '', $sq->{f}{name} // '', scalar(@men), join(' ', map { kind($_) } @men));
}
print "$_\n" for @report;

my $out = substr($data, 0, 8);
my @kept;
for my $r (@$recs) {
    next if $drop{$r->{start}};
    $out .= substr($data, $r->{start}, $r->{end} - $r->{start});
    push @kept, $r;
}
substr($out, 4, 4) = pack('V', scalar @kept);

my $check = parse($out);
die "check failed: " . scalar(@$check) . " records, expected " . scalar(@kept) . "\n" if @$check != @kept;
for my $i (0 .. $#kept) {
    my ($a, $b) = ($kept[$i]{f}, $check->[$i]{f});
    die "check failed: record $i has other fields\n" if keys %$a != keys %$b;
    for my $k (keys %$a) { die "check failed: record $i, field $k\n" unless exists $b->{$k} && $b->{$k} eq $a->{$k} }
}
printf "records: %d -> %d\n", scalar(@$recs), scalar(@kept);
if ($dry) { print "DRY RUN - nothing was written\n"; exit 0 }
my $tmp = "$file.wto_tmp";
open(my $oh, '>:raw', $tmp) or die "$tmp: $!\n";
print $oh $out;
close $oh or die "$tmp: $!\n";
rename($tmp, $file) or die "cannot replace $file: $!\n";
print "written\n";
