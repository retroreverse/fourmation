/* LICENSE.H: the activation check of FOURmation, a part of DPIFOUR.C.  It stands in a file of its own so that it can be
 * left out of a published copy. */

int valid_code(char *text)
{
    int i;
    char passkey[9] = "dpifour6";
    char *end;
    long term;
    long sum;
    long code;
    unsigned long letter;
    unsigned long digit;

    sum = 0;
    code = strtol(text, &end, 10);
    for (i = 0; i < 8; i++) {
        letter = (unsigned)passkey[i];
        digit = (unsigned)bturno[i];
        term = letter * letter * letter + digit * digit * digit + 13;
        sum += term;
    }
    if (sum == code) {
        return(1);
    }
    return(0);
}
