int main()
{
  int k[10];
  int i;
  int sum;
  i = 0;
  sum = 0;
  while (i < 4)
  {
    k[i] = i * i;
    sum = sum + k[i];
    i = i + 1;
  }
  return sum;
}
