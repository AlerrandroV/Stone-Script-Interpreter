// A program without a screen: adds its arguments.
var total = 0
for a : sys.args
  total = total + int.Parse(a)
>total @total@ de @sys.args.Count()@
