# Sales report

Reads a CSV export into typed `Sale` rows and totals revenue by region, product and month.
A missing column or a bad number is reported with its row, not skipped.

```sh
./ail run examples/sales_report                  # the sample, sales.csv
./ail run examples/sales_report my_sales.csv     # your own file, same columns
```

Output:

```text
12 sales, revenue 4456.75

By region
  South             1522.00  ##############################
  North             1013.00  ####################
  West               977.00  ###################
  East               944.75  ###################

By product
  Gizmo             1693.25  ##############################
  Gadget, large     1522.00  ###########################
  Widget            1241.50  ######################

By month
  2026-03           1803.50  ##############################
  2026-02           1414.25  ########################
  2026-01           1239.00  #####################
```

Look at: `impl csv.CsvRow for Sale` (the reader is derived from the fields) and `totals`, which
takes the key to group by as a function. `./ail test examples/sales_report/main.ail` runs its test.
