						d.write('<tr>');
							d.write('<td class="title" width="450px" height="0px"></td>');
							d.write('<td class="title" width="0px" height="0px"></td>');
							d.write('<td class="title" width="400px" height="0px"></td>');
						d.write('</tr>');

						d.write('<tr>');
							//d.write('<td rowspan="2" background="Images/title.jpg" valign="middle" nowrap width="200px" height="110px" align="center" class="logo">');
							//	<!--logo-->
								//d.write('<img width="100px" height="100px" src="Images/usmc_logo.jpg">');
						//	d.write('</td>');
							d.write('<td colspan="3"background="Images/title.jpg" width="850px" valign="bottom" height="80px" class="title_inner" align="center">');
							//	<!--title-->
							d.write('<a href="blog.html?mission=' + last_mission + '" target="_self" class="title1">');
									d.write(BlogName);
									d.write('</a>');
							d.write('</td>');
							//d.write('<td class="title"></td>');
						d.write('</tr>');
																					
						d.write('<tr>');
							d.write('<td colspan="3" background="Images/sub_title.jpg" height="30px" valign="middle" class="subtitle_inner" align="center">');
						//		<!--subtitle-->
									d.write(BlogSubTitle);
							d.write('</td>');
							//d.write('<td class="title"></td>');
						d.write('</tr>');
						d.write('<tr>');
							d.write('<td align="left" valign="middle" height="20px" class="motto" colspan="2">');
					//			<!--motto-->
									d.write(Motto);
							d.write('</td>');
							d.write('<td align="right" valign="middle" class="date">');
					//			<!--date-->
									if (SHOW_DATE == true)
									{
										d.write(BlogDate);
									}
									else
									{
										d.write('&nbsp;');
									}
							d.write('</td>');
						d.write('</tr>');