use strict; use warnings;
use Test::More;
use Test::PDL;
use PDL;
use PDL::IO::Matlab qw(matlab_read);

# Files written by Matlab, distributed with matio. The expected values are from
# matio_test_cases.m in the same directory.
my $dir = 'matio-1.5.30/test/datasets';
plan skip_all => "no $dir" unless -d $dir;

for my $f ('compressed_le', PDL::IO::Matlab::_have_hdf5() ? 'compressed_hdf_le' : ()) {
  my $file = "$dir/matio_test_cases_$f.mat";
  my $mat = PDL::IO::Matlab->new($file, '<');
  is_pdl $mat->read('var1'), sequence(20)->reshape(4,5)+1, "$f: read by name";
  is $mat->read('var1')->hdr->{NAME}, 'var1', "$f: name in header";

  my $text = $mat->read('var24');
  is $text->[0], join('', 'a'..'z'), "$f: char, first row";
  is scalar(@$text), 4, "$f: char, number of rows";
  is_deeply $mat->read('var95'),
    ["\x{628}\x{62c}\x{644}\x{6cc}", "\x{111}i\x{1ec7}n"], "$f: char, not ASCII";

  is_deeply $mat->read('var25'), {}, "$f: struct without fields";
  my $s = $mat->read('var28');
  is scalar(@$s), 2, "$f: 2x1 struct";
  is_pdl $s->[1]{field1}, pdl([14]), "$f: struct, scalar field";
  is_pdl $s->[1]{field2}, sequence(12)->reshape(3,4)+15, "$f: struct, matrix field";
  is $mat->read('var50')->[1]{field1}, '1234567890!@#$%^&*()-_=+`~', "$f: struct, char field";

  is_deeply $mat->read('var51'), [], "$f: empty cell";
  my $c = $mat->read('var53');
  is_deeply [map scalar(@$_), @$c], [3,3], "$f: 2x3 cell is nested";
  is_pdl $c->[0][1], pdl([5,8],[6,9],[7,10]), "$f: c{1,2}";
  is $mat->read('var65')->[1][0], join('', 'A'..'Z'), "$f: cell of char";
  is $mat->read('var93')->[1][2]->nelem, 0, "$f: empty cell element";
  is scalar(@{$mat->read('var92')}), 4, "$f: 4x1 cell is flat";

  {
    my @warnings;
    local $SIG{__WARN__} = sub { push @warnings, @_ };
    is_deeply $mat->read('var48'), {field1=>undef, field2=>undef}, "$f: unsupported inside struct";
    is scalar(@warnings), 2, "$f: and warns";
    like $warnings[0], qr/undef for field1: .*Sparse/, "$f: warning has name and reason";
  }
  for (
    [['var21'], qr/'var21': .*Sparse/, 'unsupported variable'],
    [['nosuch'], qr/'nosuch': no such variable/, 'no such variable'],
    [['var50','nosuch'], qr/'var50': not a 1x1 struct/, 'path through a struct array'],
    [['var48','nosuch'], qr/'nosuch': no such field/, 'no such field'],
    [['var1','x'], qr/'var1': not a struct/, 'path through a matrix'],
    [[], qr/no variable name/, 'no name'],
  ) {
    my ($path, $re, $label) = @$_;
    eval { $mat->read(@$path) };
    like $@, $re, "$f: $label";
  }
  my ($err, $x, $name) = $mat->read_next;
  is $name, 'var1', "$f: read does not affect read_next";
  is $err, 0, "$f: read_next, no error";
  $mat->close;

  $mat = PDL::IO::Matlab->new($file, '<', {onedr=>0});
  is_deeply [map scalar(@$_), @{$mat->read('var92')}], [1,1,1,1], "$f: onedr=>0 keeps 4x1 cell nested";
  $mat->close;
}

done_testing;
