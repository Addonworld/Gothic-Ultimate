# wypisuje oryginalna rozmowe postaci z czesci 2: perl wypisz.pl ou.tsv nazwa katalog
#   nazwa.txt: numer|kwestia, B: Bezimienny, X: ktos inny;  nazwa.id: numer i identyfikator kwestii
use strict; use utf8; my($ou,$n,$out)=@ARGV; my(%g,%v); my $i=0; open F,"<:utf8",$ou or die;
while(<F>){chomp; my($id,$t)=split/\t/,$_,2; next unless $id=~/^(?:DIA|INFO|B)_(?:Addon_)?(?:PC_)?\Q$n\E(?:ow|nw|di|djg|fm|adw|city|nachtreffen|_|preteach|sld|mil)/i;
 my($v,$o)=$id=~/_(\d+)_(\d+)$/ or next; (my $k=$id)=~s/_\d+_\d+$//; $v{$v}++ if $v!=15; push @{$g{$k}},[$id,$t,$v,$o,$i++]}
my($m)=sort{$v{$b}<=>$v{$a}}keys %v; open O,">:utf8","$out/$n.id"; open T,">:utf8","$out/$n.txt"; my $c=0;
for my $k(sort keys %g){(my $s=$k)=~s/^DIA_(Addon_)?//i; print T "# $s\n"; for(sort{$a->[3]<=>$b->[3]||$a->[4]<=>$b->[4]}@{$g{$k}}){ if($_->[2]==15){print T "B: $_->[1]\n"}elsif($_->[2]!=$m){print T "X: $_->[1]\n"}else{$c++; print O "$c\t$_->[0]\n"; print T "$c|$_->[1]\n"}}}
print "$n glos $m kwestii $c inne: ",join(",",map{"$_=$v{$_}"}grep{$_!=$m}sort keys %v),"\n";
