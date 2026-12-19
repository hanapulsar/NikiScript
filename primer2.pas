var choice;
begin
  again: read(choice);
  case choice of
    1: write('Выбрано 1');
    2: begin
         write('Выбрано 2 - выход');
         goto finish;
       end;
    else begin
      write('Неверно, повторите');
      goto again;
    end;
  end;
  finish: write('Конец');
end.