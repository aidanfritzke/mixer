#include "test.h"

int g_test_checks;
int g_test_failures;

int main(void)
{
    printf("protocol\n");
    suite_protocol();
    printf("conditioning\n");
    suite_conditioning();
    printf("tapers\n");
    suite_tapers();
    printf("tap tempo\n");
    suite_tap_tempo();
    printf("display\n");
    suite_display();
    printf("fmt\n");
    suite_fmt();
    printf("mixer\n");
    suite_mixer();
    printf("session\n");
    suite_session();

    printf("\n%d checks, %d failures\n", g_test_checks, g_test_failures);
    return g_test_failures == 0 ? 0 : 1;
}
