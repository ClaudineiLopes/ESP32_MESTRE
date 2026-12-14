#include <unity.h>

#include <string.h>

#include "config_validation.h"
#include "web_page.h"

struct TestDevice {
  uint8_t pin;
};

struct TestModule {
  uint8_t id;
};

void testEsp32OutputPinValidation() {
  TEST_ASSERT_TRUE(isEsp32OutputCapableGpio(2));
  TEST_ASSERT_TRUE(isEsp32OutputCapableGpio(25));
  TEST_ASSERT_FALSE(isEsp32OutputCapableGpio(6));
  TEST_ASSERT_FALSE(isEsp32OutputCapableGpio(34));
  TEST_ASSERT_FALSE(isEsp32OutputCapableGpio(255));
}

void testDevicePinsMustBeValidAndUnique() {
  const TestDevice valid[] = {{2}, {25}};
  const TestDevice duplicate[] = {{2}, {2}};
  const TestDevice inputOnly[] = {{34}};

  TEST_ASSERT_TRUE(hasValidUniqueOutputPins(valid, 2));
  TEST_ASSERT_FALSE(hasValidUniqueOutputPins(duplicate, 2));
  TEST_ASSERT_FALSE(hasValidUniqueOutputPins(inputOnly, 1));
  TEST_ASSERT_TRUE(hasValidUniqueOutputPins(valid, 0));
}

void testSlaveIdsMustMatchUsableIpHostOctetsAndBeUnique() {
  const TestModule unique[] = {{101}, {102}};
  const TestModule duplicate[] = {{101}, {101}};

  TEST_ASSERT_TRUE(isValidSlaveId(101, 101));
  TEST_ASSERT_FALSE(isValidSlaveId(101, 102));
  TEST_ASSERT_FALSE(isValidSlaveId(0, 0));
  TEST_ASSERT_FALSE(isValidSlaveId(255, 255));
  TEST_ASSERT_TRUE(hasUniqueSlaveIds(unique, 2));
  TEST_ASSERT_FALSE(hasUniqueSlaveIds(duplicate, 2));
}

void testMultipleSlaveCardsHaveValidUniqueMarkup() {
  const SlaveConfig modules[] = {
      {101, IPAddress(192, 168, 1, 101),
       {{2, "Garagem", "Portão", DeviceMode::Toggle, 0}}},
      {102, IPAddress(192, 168, 1, 102),
       {{2, "Garagem", "Portão", DeviceMode::Pulse, 1000}}},
  };
  String html;
  appendSlaveCard(html, modules[0]);
  appendSlaveCard(html, modules[1]);
  const char *output = html.c_str();

  TEST_ASSERT_NOT_NULL(strstr(output, "id=\"module-heading-101\">Módulo escravo 101</h2>"));
  TEST_ASSERT_NOT_NULL(strstr(output, "id=\"module-heading-102\">Módulo escravo 102</h2>"));
  TEST_ASSERT_NOT_NULL(strstr(output, "id=\"control_e101_p2\""));
  TEST_ASSERT_NOT_NULL(strstr(output, "id=\"control_e102_p2\""));
  TEST_ASSERT_NULL(strstr(output, "id=\"\""));
  TEST_ASSERT_NULL(strstr(output, "</h2></p>"));
}

void setUp() {}
void tearDown() {}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(testEsp32OutputPinValidation);
  RUN_TEST(testDevicePinsMustBeValidAndUnique);
  RUN_TEST(testSlaveIdsMustMatchUsableIpHostOctetsAndBeUnique);
  RUN_TEST(testMultipleSlaveCardsHaveValidUniqueMarkup);
  return UNITY_END();
}
