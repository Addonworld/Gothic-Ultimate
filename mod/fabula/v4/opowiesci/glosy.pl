# Przepisuje kwestie z watki.txt do kwestie/GLOS_xx.txt, z ktorych program AI nagrywa glosy.
# Wiersze nad znacznikiem zostaja bez zmian. Uruchamia to nagraj_glosy.bat.
use strict; use warnings; my $dir = shift or die "folder?"; my $znak = "# --- ponizej: z watki.txt, nie edytuj tutaj";
sub bloki { my ($p, $f) = @_; open my $h, '<', $p or die "$p: $!"; my $id; while(<$h>) { s/[\r\n\s]+$//; next if $_ eq '' || /^#/; if(/^\[(.+?)\]/) { $id = uc $1; next } $f->($id, $_) if defined $id; } }
my (%glos, %nr, %w);
bloki("$dir/watki.txt", sub { $glos{$_[0]} = $1 if $_[1] =~ /^glos=(\d+)/ });
for my $v ('czysta','pasty') {
  (%nr, %w) = ();
  bloki("$dir/$v/watki.txt", sub { my ($id, $l) = @_; return unless $l =~ /^([BN]): (.*)/; my $g = $1 eq 'B' ? '15' : ($glos{$id} // '00'); push @{$w{$g}}, sprintf("DIA_WATEK_%s_%s_%02d\t%s\n", $id, $g, $nr{$id}++, $2) });
  for my $g (sort keys %w) {
    my $p = "$dir/$v/kwestie/GLOS_$g.txt"; my $stare = "# Kwestie (glos $g)\n";
    if(open my $h, '<', $p) { local $/; $stare = <$h>; close $h; $stare =~ s/\Q$znak\E.*//s; }
    open my $o, '>', $p or die "$p: $!"; print $o $stare, "$znak\n", @{$w{$g}}; close $o;
  }
  print "$v: ", scalar(map { @$_ } values %w), " kwestii\n";
}
