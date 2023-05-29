#include <bbu.h>
#include <boot.h>
#include <bootm.h>
#include <common.h>
#include <deep-probe.h>
#include <environment.h>
#include <fcntl.h>
#include <globalvar.h>

static int spider_board_probe(struct device *dev)
{
      /* Do some board-specific setup */
      return 0;
}

static const struct of_device_id spider_board_of_match[] = {
      { .compatible = "pliops,spider-mk1-evk" },
      { /* sentinel */ },
};

static struct driver spider_board_driver = {
      .name = "board-spider",
      .probe = spider_board_probe,
      .of_compatible = spider_board_of_match,
};
device_platform_driver(spider_board_driver);
