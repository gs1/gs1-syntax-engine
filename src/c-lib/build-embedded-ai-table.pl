#!/usr/bin/perl -Tw

#
#  This script can be used to build the embedded AI table (in ai.c) from the
#  Syntax Dictionary, together with the sorted list of valid DL key-qualifier
#  sequences derived from its dlpkey attributes.
#
#      cat gs1-syntax-dictionary.txt | ./build-embedded-ai-table.pl > aitable.inc
#

use strict;


use constant NUM_COMPONENTS => 5;
use constant NUM_LINTERS => 3;


my $ai_rx = qr/
    (
        (0\d)
    |
        ([1-9]\d{1,3})
    )
/x;

my $ai_rng_rx = qr/${ai_rx}(-${ai_rx})?/;

my $flags_rx = qr/
    [
        *?!"%&'()+,.:;<=>@[_`{|}~
        \$  \-  \/  \\  \]  \^
    ]+
/x;

my $type_mand_rx = qr/
    [XNYZ]
    (
        ([1-9]\d?)
        |
        (\.\.[1-9]\d?)
    )
/x;

my $type_opt_rx = qr/
    \[${type_mand_rx}\]
/x;

my $type_rx = qr/
    (
        ${type_mand_rx}
        |
        ${type_opt_rx}
    )
/x;

my $comp_rx = qr/
    ${type_rx}
    (,\w+)*
/x;

my $spec_rx = qr/
    ${comp_rx}
    (\s+${comp_rx})*
/x;

my $keyval_rx = qr/
    (
        (\w+)
        |
        (\w+=\S+)
    )
/x;

my $title_rx = qr/\S.*\S/;

# 123  *  N13,csum,key X0..17  req=01,321 ex=42,101 dlpkey=22,10  # EXAMPLE TITLE
my $entry_rx = qr/
    ^
    (?<ais>${ai_rng_rx})
    (
        \s+
        (?<flags>${flags_rx})
    )?
    \s+
    (?<spec>${spec_rx})
    (
        \s+
        (?<keyvals>
            (${keyval_rx}\s+)*
            ${keyval_rx}
        )
    )?
    (
        \s+
        \#
        \s
        (?<title>${title_rx})
    )?
    \s*
    $
/x;

my @dl_key_qualifiers;

my %specs;
my @entries;

while (<>) {

    chomp;

    $_ =~ /^#/ and next;
    $_ =~ /^\s*$/ and next;

    $_ =~ $entry_rx or die "Bad entry: $_";

    my $ais = $+{ais};
    my $flags = $+{flags} || '';
    my $spec = $+{spec};
    my $keyvals = $+{keyvals} || '';
    my $title = $+{title} || '';

    # Components are emitted once per distinct spec, named after it,
    # e.g. N6_yymmd0__N8o_yyyymmd0, and shared by its AIs
    my @comps = split(/\s+/, $spec);
    @comps <= NUM_COMPONENTS or die "Too many components: $_";
    my (@names, @defs);
    foreach (@comps) {

        (my $cset, my $linters) = split(',', $_, 2);

        (my $opt, $cset, my $len) = $cset =~ /^(\[?)(.)(.*?)\]?$/;

        $len = "1$len" if $len =~ /^\.\./;
        $len = "$len..$len" if $len !~ /\./;
        (my $min, my $max) = $len =~ /^(\d+)\.\.(\d+)$/;

        my @linters = split(',', $linters || '', NUM_LINTERS);

        push @names, join('_', $cset . ($min == $max ? $min : "${min}_$max") . ($opt ? 'o' : ''), @linters);

        $#linters = NUM_LINTERS - 1;
        push @defs, sprintf('COMP( %s,%2d,%2d,%s,%s )', $cset, $min, $max, $opt ? 'OPT' : 'MAN',
            join(',', map { defined $_ ? $_ : '_' } @linters));

    }
    my $name = 'spec_' . join('__', @names);
    !$specs{$name} || "@{$specs{$name}}" eq "@defs" or die "Spec name $name is not unique: $_";
    $specs{$name} = [ @defs ];

    # As the loader, a range is of AIs having the same width and differing only in an ascending final digit
    if ($ais =~ /^(\d+)-(\d+)$/) {
        length($1) == length($2) && substr($1, 0, -1) eq substr($2, 0, -1) && $1 lt $2 or die "Bad AI range: $_";
    }
    $ais = "$ais-$ais" if $ais !~ /-/;
    (my $aimin, my $aimax) = $ais =~ /^(\d+)-(\d+)$/;

    my $fnc1 = $flags =~ /\*/ ? 'NO_FNC1' : 'DO_FNC1';
    my $dlDataAttr = $flags =~ /\?/ ? 'DL_DATA_ATTR' : 'NO_DATA_ATTR';

    $keyvals =~ s/\s+/ /g;

    # Each dlpkey alternative yields the key followed by every subset of its
    # qualifiers, in order, as gs1_populateDLkeyQualifiers() does at run time
    foreach (split(' ', $keyvals)) {
        my @alternatives = /^dlpkey$/ ? ('') : /^dlpkey=(.*)$/ ? split(/\|/, $1) : next;
        foreach my $alternative (@alternatives) {
            foreach my $ai ($aimin..$aimax) {
                my @sequences = ($ai);
                foreach my $qualifier (split(',', $alternative)) {
                    push @sequences, map { "$_ $qualifier" } @sequences;
                }
                push @dl_key_qualifiers, @sequences;
            }
        }
    }

    $keyvals = sprintf("%-62s", "\"$keyvals\",");

    $title =~ s/²/^2/;
    $title =~ s/³/^3/;
    $title = sprintf("%-27s", "\"$title\"");

    push @entries, [ sprintf('%-6s', "\"$aimin\""), "'" . substr($aimax, -1) . "'", $fnc1, $dlDataAttr, "$name,", $keyvals, $title ];

}

# Align the specs into columns, in natural order, e.g. X1_2 before X1_10
sub natural { (my $k = shift) =~ s/(\d+)/sprintf('%03d', $1)/ge; return $k; }
my ($namewidth, $compwidth) = (0, 0);
foreach (keys %specs) {
    $namewidth = length($_) if length($_) > $namewidth;
    foreach (@{$specs{$_}}) { $compwidth = length($_) if length($_) > $compwidth; }
}
foreach (sort { natural($a) cmp natural($b) } keys %specs) {
    printf("static const struct aiComponent %-${namewidth}s = { %s };\n", "$_\[\]",
        join('', map { sprintf("%-*s", $compwidth + 2, "$_,") } @{$specs{$_}}) . 'SPEC_END');
}

print "\n";
print "static const struct aiEntry embedded_ai_table[] = {\n";
my $width = 0;
foreach (@entries) { $width = length($_->[4]) if length($_->[4]) > $width; }
printf("\tAI_ENTRY( %s, %s, %s, %s, %-${width}s %s%s ),\n", @$_) foreach @entries;
print "\tAI_ENTRY_TERMINATOR\n";
print "};\n";

print "\n";
print "static const char *const embedded_dl_key_qualifiers[] = {\n";
print "\t\"$_\",\n" foreach sort @dl_key_qualifiers;
print "};\n";
