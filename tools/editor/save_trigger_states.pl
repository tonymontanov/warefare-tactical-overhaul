#!/usr/bin/perl
# Shows the state of the triggers of a mission recorded in a battle save: did a trigger fire, is it active now.
#
#   perl save_trigger_states.pl <save.sav> <mission.triggers> [<guid> ...]
#     save.sav          a battle save: Documents\Warfare\profiles\<id>\saves\<hash>.sav (tens of MB)
#     mission.triggers  the .triggers of the same mission, as it was when the battle started
#     guid              show only these triggers (by default all of them)
#
# Output per trigger: guid, name, "left N" - executions left (0: it fired as many times as ExecNumber allows; an
# unlimited trigger, ExecNumber 0, stays 0), "on"/"off" - active now, then the same pair as loaded from the .triggers.
#
# Format (found on the saves of «Пилигрим», 2026-11-25; memo, section 11): the save holds two tables of the triggers,
# each a u32 count of records and records of 9 bytes: u16 guid, u8 0, u8 index, u32 counter, u8 flag. Every trigger
# has the record of index 0 (counter - executions left, flag - active) and one more record for every lasting action
# among its actions (a_waitTime, a_showDialog, one of the actions of a script scene). The records go in the order of
# the triggers in the .triggers. The first table is the current state; the second one stays as loaded: ExecNumber and
# active="..." of the file. A table is accepted only when its records of index 0 name exactly the triggers of the
# file, in their order.
use strict; use warnings;

die "usage: perl save_trigger_states.pl <save.sav> <mission.triggers> [<guid> ...]\n" unless @ARGV >= 2;
my ($save, $trig, @only) = @ARGV;
my %only = map { $_ => 1 } @only;

open(my $tf, '<:raw', $trig) or die "$trig: $!\n";
my $t = do { local $/; <$tf> };
close $tf;
my @triggers;
while ($t =~ /<Trigger ([^>]*)>\s*<Name>(.*?)<\/Name>/sg) {
    my ($attr, $name) = ($1, $2);
    my ($guid) = $attr =~ /guid="(\d+)"/;
    push @triggers, { guid => $guid, name => $name };
}
die "no triggers in $trig\n" unless @triggers;

open(my $sf, '<:raw', $save) or die "$save: $!\n";
my $d = do { local $/; <$sf> };
close $sf;

my $key = pack('v C C', $triggers[0]{guid}, 0, 0);
my @tables;
my $p = -1;
CANDIDATE: while (($p = index($d, $key, $p + 1)) >= 0) {
    next if $p < 4;
    my $count = unpack('V', substr($d, $p - 4, 4));
    next if $count < @triggers || $count > 20 * @triggers || $p + 9 * $count > length $d;
    my %state;
    my @seq;
    for my $i (0 .. $count - 1) {
        my ($g, $z, $idx, $val, $flag) = unpack('v C C V C', substr($d, $p + 9 * $i, 9));
        next CANDIDATE if $z != 0;
        next unless $idx == 0;
        push @seq, $g;
        $state{$g} = [$val, $flag];
    }
    next unless @seq == @triggers;
    for my $i (0 .. $#seq) { next CANDIDATE if $seq[$i] != $triggers[$i]{guid} }
    push @tables, \%state;
}
die "no table of the triggers of $trig in $save (another mission, another version of the .triggers or format?)\n" unless @tables;
warn "found " . scalar(@tables) . " tables, expected 2; the first one is shown as the current state\n" if @tables != 2;

my ($now, $init) = @tables;
for my $tr (@triggers) {
    next if @only && !$only{$tr->{guid}};
    my $s = $now->{$tr->{guid}};
    my $i = $init ? $init->{$tr->{guid}} : undef;
    printf "%6d  %-36s left %d %-3s   (file: exec %s %s)\n", $tr->{guid}, $tr->{name}, $s->[0], $s->[1] ? 'on' : 'off',
        $i ? $i->[0] : '?', $i ? ($i->[1] ? 'on' : 'off') : '?';
}
