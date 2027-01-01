// juntar.ss OUT FILES...: one file with what the others have.
var partes = []
for i = 1 .. sys.args.Count() - 1
  partes.Add(file.Read(sys.args[i]))
file.Write(sys.args[0], string.Join("+", partes))
>@string.Join(" ", file.List())@
