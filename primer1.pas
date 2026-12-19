var res;

function fact(n);
begin
  if n <= 1 then
    return 1
  else
    return n * fact(n - 1);
end;

begin
  res := fact(5);
  write('5! = ' + res);
end.