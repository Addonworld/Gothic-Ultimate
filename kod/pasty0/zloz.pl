# sklada teksty/*.txt w kwestie/GLOS_xx.txt (glos wedlug numeru w identyfikatorze): perl zloz.pl
#   id/kwestie.id: identyfikatory z gry, do sprawdzenia, czy kwestia istnieje w grze
use strict; use utf8; use open qw(:std :encoding(UTF-8)); my(%ou,%g,%b); my $n=0;
open my $o,'<',"id/kwestie.id" or die; while(<$o>){ $ou{uc $1}=$1 if /^(\S+)/ }
for my $f (glob 'teksty/*.txt'){ open my $i,'<',$f; while(<$i>){ s/\s+$//; next if /^#/ or !/\S/; my($k,$t)=/^([^|]+)\|(.+)$/ or die $_; my $x=$ou{uc "DIA_$k"} or do{ warn "nie ma w grze: $k\n"; next }; warn "dwa razy: $k\n" if $b{uc $x}++; my($v)=$x=~/_(\d\d)_\d+$/ or die $x; $v=17 if $v==16; # drugi glos kobiecy nie ma profilu
  push @{$g{$v}},"$x\t$t\n"; $n++ } }
mkdir 'kwestie'; for my $v (keys %g){ open my $w,'>:raw:encoding(UTF-8)',"kwestie/GLOS_$v.txt"; print $w "# Khorinis w rozdziale 0, glos $v\n",@{$g{$v}} } print "kwestii $n, glosow ",scalar(keys %g),"\n";
